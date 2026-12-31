import CoreBluetooth
import EventKit
import UIKit

@MainActor
@Observable
final class Watch: NSObject {
    static let service = CBUUID(string: "6F6D6D61-0001-4B1E-9D5C-2F7A31C08E54")
    static let toWatch = CBUUID(string: "6F6D6D61-0002-4B1E-9D5C-2F7A31C08E54")
    static let fromWatch = CBUUID(string: "6F6D6D61-0003-4B1E-9D5C-2F7A31C08E54")
    static let name = "Ommatidion"

    enum State { case off, notAllowed, looking, joining, old, joined }
    private(set) var state = State.looking
    private(set) var version = ""
    private(set) var battery = -1
    private(set) var lastAsk = ""
    private(set) var radio: Radio?
    private(set) var posts: [RadioPost] = []
    @ObservationIgnored private var looking = false
    var radioOld: Bool { !version.isEmpty && version.compare("0.6.0", options: .numeric) == .orderedAscending }

    let desk: Desk
    @ObservationIgnored private var central: CBCentralManager!
    @ObservationIgnored private var peer: CBPeripheral?
    @ObservationIgnored private var rx: CBCharacteristic?
    @ObservationIgnored private var joiner = Talk.Joiner()
    @ObservationIgnored private var queue: [Data] = []
    @ObservationIgnored private var writing = false

    init(desk: Desk) {
        self.desk = desk
        super.init()
        central = CBCentralManager(delegate: self, queue: .main, options: [CBCentralManagerOptionRestoreIdentifierKey: "watch"])
        NotificationCenter.default.addObserver(forName: .EKEventStoreChanged, object: nil, queue: .main) { [weak self] _ in
            Task { @MainActor in self?.push(weather: false) }
        }
    }

    func look() {
        guard central.state == .poweredOn, rx == nil else { return }
        if let p = central.retrieveConnectedPeripherals(withServices: [Self.service, CBUUID(string: "180F")]).first(where: { $0.name == Self.name }) { peer = p }
        if peer == nil, let s = UserDefaults.standard.string(forKey: "watch"), let id = UUID(uuidString: s) { peer = central.retrievePeripherals(withIdentifiers: [id]).first }
        if let p = peer { join(p) } else { state = .looking; central.scanForPeripherals(withServices: nil) }
    }

    private func join(_ p: CBPeripheral) {
        peer = p
        p.delegate = self
        central.stopScan()
        if state != .old { state = .joining }
        if p.state == .connected { p.discoverServices([Self.service]) } else { central.connect(p) }
    }

    func lookAtRadio(_ on: Bool) {
        looking = on
        send(.init(kind: .look, load: Data((on ? "1" : "0").utf8)))
    }

    func set(_ r: Radio) {
        radio = r
        send(.init(kind: .set, load: Data(r.text.utf8)))
    }

    func say(_ text: String, on channel: Int) {
        let t = Talk.clean(text, most: 200)
        guard !t.isEmpty else { return }
        send(.init(kind: .say, load: Data("\(channel)\t\(t)".utf8)))
    }

    private func drop() {
        radio = nil
        rx = nil
        queue = []
        writing = false
        joiner = .init()
    }

    func send(_ m: Talk.Message) {
        guard let p = peer, rx != nil else { return }
        queue += Talk.pieces(m, room: min(244, p.maximumWriteValueLength(for: .withoutResponse)))
        pump()
    }

    private func pump() {
        guard !writing, let p = peer, let rx, !queue.isEmpty else { return }
        writing = true
        p.writeValue(queue.removeFirst(), for: rx, type: .withResponse)
    }

    func push(weather: Bool) {
        Task {
            await awake {
                if weather, let m = await self.desk.answer(.init(kind: .askWeather)), m.kind == .weather { self.send(m) }
                if let m = await self.desk.answer(.init(kind: .askDays)), m.kind == .days { self.send(m) }
            }
        }
    }

    private func awake(_ work: @escaping () async -> Void) async {
        let id = UIApplication.shared.beginBackgroundTask()
        await work()
        UIApplication.shared.endBackgroundTask(id)
    }

    private func got(_ m: Talk.Message) {
        if m.kind == .hello {
            let f = String(decoding: m.load, as: UTF8.self).split(separator: "\t")
            if f.count >= 3 { version = String(f[1]); battery = Int(f[2]) ?? -1 }
            return
        }
        if m.kind == .radio { if let r = Radio(String(decoding: m.load, as: UTF8.self)) { radio = r }; return }
        if m.kind == .posts { posts = RadioPost.read(String(decoding: m.load, as: UTF8.self)); return }
        lastAsk = switch m.kind { case .askWeather: "weather"; case .askDays: "calendar"; case .fetch: m.load.starts(with: Data("map:".utf8)) ? "a map" : m.load.starts(with: Data("here:".utf8)) ? "your place" : "the internet"; default: "" }
        Task { await awake { if let r = await self.desk.answer(m) { self.send(r) } } }
    }
}

extension Watch: @preconcurrency CBCentralManagerDelegate, @preconcurrency CBPeripheralDelegate {
    func centralManagerDidUpdateState(_ c: CBCentralManager) {
        switch c.state {
        case .poweredOn: look()
        case .unauthorized: drop(); state = .notAllowed
        default: drop(); state = .off
        }
    }

    func centralManager(_ c: CBCentralManager, willRestoreState d: [String: Any]) {
        peer = (d[CBCentralManagerRestoredStatePeripheralsKey] as? [CBPeripheral])?.first
        peer?.delegate = self
    }

    func centralManager(_ c: CBCentralManager, didDiscover p: CBPeripheral, advertisementData a: [String: Any], rssi: NSNumber) {
        if p.name == Self.name || a[CBAdvertisementDataLocalNameKey] as? String == Self.name { join(p) }
    }

    func centralManager(_ c: CBCentralManager, didConnect p: CBPeripheral) {
        UserDefaults.standard.set(p.identifier.uuidString, forKey: "watch")
        p.discoverServices([Self.service])
    }

    func centralManager(_ c: CBCentralManager, didFailToConnect p: CBPeripheral, error: Error?) { again(p) }
    func centralManager(_ c: CBCentralManager, didDisconnectPeripheral p: CBPeripheral, error: Error?) { again(p) }

    private func again(_ p: CBPeripheral) {
        guard p.identifier == peer?.identifier else { return }
        drop()
        state = .joining
        central.connect(p)
    }

    func peripheral(_ p: CBPeripheral, didModifyServices s: [CBService]) {
        drop()
        p.discoverServices([Self.service])
    }

    func peripheral(_ p: CBPeripheral, didDiscoverServices error: Error?) {
        guard let s = p.services?.first(where: { $0.uuid == Self.service }) else { state = .old; return }
        p.discoverCharacteristics([Self.toWatch, Self.fromWatch], for: s)
    }

    func peripheral(_ p: CBPeripheral, didDiscoverCharacteristicsFor s: CBService, error: Error?) {
        guard let tx = s.characteristics?.first(where: { $0.uuid == Self.fromWatch }) else { state = .old; return }
        p.setNotifyValue(true, for: tx)
    }

    func peripheral(_ p: CBPeripheral, didUpdateNotificationStateFor c: CBCharacteristic, error: Error?) {
        guard error == nil, c.isNotifying else { drop(); return }
        rx = c.service?.characteristics?.first { $0.uuid == Self.toWatch }
        state = .joined
        send(.init(kind: .hi, load: Data("\(Talk.version)".utf8)))
        if looking { lookAtRadio(true) }
        push(weather: true)
    }

    func peripheral(_ p: CBPeripheral, didUpdateValueFor c: CBCharacteristic, error: Error?) {
        if let v = c.value, let m = joiner.add(v) { got(m) }
    }

    func peripheral(_ p: CBPeripheral, didWriteValueFor c: CBCharacteristic, error: Error?) {
        writing = false
        if error != nil { queue = [] }
        pump()
    }
}
