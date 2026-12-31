import CryptoKit
import Foundation

struct Channel: Equatable, Identifiable {
    var name: String
    var key: Data
    var id = UUID()

    static let openKey = Data([0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01])
    static let corePublic = Data([0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a, 0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72])

    static func == (a: Channel, b: Channel) -> Bool { a.name == b.name && a.key == b.key }

    static func hashtag(_ s: String) -> Channel {
        let n = "#" + Talk.clean(s, most: 31).lowercased().filter { $0.isLetter || $0.isNumber || $0 == "-" }
        return Channel(name: n, key: Data(SHA256.hash(data: Data(n.utf8)).prefix(16)))
    }

    static func secret(_ s: String, net: Radio.Net) -> Channel {
        Channel(name: Talk.clean(s, most: net == .tastic ? 11 : 32), key: Data(SymmetricKey(size: net == .tastic ? .bits256 : .bits128).withUnsafeBytes(Array.init)))
    }

    func isOpen(_ net: Radio.Net) -> Bool {
        switch net {
        case .core: name.hasPrefix("#") || key == Self.corePublic
        case .tastic: key.count <= 1 || (key.count == 16 && key.prefix(15) == Self.openKey.prefix(15))
        }
    }
}

struct Radio: Equatable {
    enum Net: Int, CaseIterable, Identifiable { case tastic, core; var id: Int { rawValue }; var title: String { self == .tastic ? "Meshtastic" : "MeshCore" } }

    static let presets: [(Int, String)] = [(0, "LongFast"), (1, "LongSlow"), (7, "LongMod"), (9, "LongTurbo"), (4, "MediumFast"), (3, "MediumSlow"), (16, "MediumTurbo"), (6, "ShortFast"), (5, "ShortSlow"), (8, "ShortTurbo")]
    static let most = 8

    var net = Net.tastic
    var on = false
    var preset = 0, slot = 0
    var khz = 910525, bw = 625, sf = 7, cr = 5
    var name = ""
    var channels: [Net: [Channel]] = [.tastic: [], .core: []]
    var state = 0, heard = 0, broken = 0, tuned = 0

    var presetName: String { Self.presets.first { $0.0 == preset }?.1 ?? "LongFast" }
    var slots: Int { [1: 208, 7: 208, 8: 52, 9: 52, 16: 52][preset] ?? 104 }
    var here: [Channel] { channels[net] ?? [] }
    func title(_ c: Channel) -> String { c.name.isEmpty ? presetName : c.name }

    var text: String {
        var l = [["R", "\(net.rawValue)", on ? "1" : "0", "\(preset)", "\(slot)", "\(khz)", "\(bw)", "\(sf)", "\(cr)", Talk.clean(name, most: 24)]]
        for n in Net.allCases { l += (channels[n] ?? []).prefix(Self.most).map { ["C", "\(n.rawValue)", Talk.clean($0.name, most: n == .tastic ? 11 : 32), $0.key.map { String(format: "%02x", $0) }.joined()] } }
        return l.map { $0.joined(separator: "\t") + "\n" }.joined()
    }

    init() {}

    init?(_ text: String) {
        var seen = false
        for l in text.split(separator: "\n") {
            let f = l.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            switch f[0] {
            case "R":
                let v = f.dropFirst().prefix(8).compactMap(Int.init)
                guard f.count >= 10, v.count == 8, let n = Net(rawValue: v[0]) else { return nil }
                net = n; on = v[1] == 1; preset = v[2]; slot = v[3]; khz = v[4]; bw = v[5]; sf = v[6]; cr = v[7]; name = f[9]
                seen = true
            case "C":
                guard f.count >= 4, let n = Int(f[1]).flatMap(Net.init), let k = Data(hex: f[3]) else { return nil }
                channels[n, default: []].append(Channel(name: f[2], key: k))
            case "S":
                let v = f.dropFirst().compactMap(Int.init)
                if v.count >= 4 { state = v[0]; heard = v[1]; broken = v[2]; tuned = v[3] }
            default: break
            }
        }
        if !seen { return nil }
    }

    func same(_ o: Radio) -> Bool { text == o.text }

    var trouble: String? {
        if Talk.clean(name).isEmpty { return "Enter a name." }
        if net == .core {
            let half = bw / 20 + 1
            if khz < 902_000 + half || khz > 928_000 - half { return "Use a frequency from 902 to 928 MHz." }
        }
        return nil
    }
}

struct RadioPost: Equatable, Identifiable {
    var id: String
    var mine: Bool
    var channel, state, hops: Int
    var at: Date
    var who, text: String

    static func read(_ s: String) -> [RadioPost] {
        s.split(separator: "\n").compactMap { l in
            let f = l.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard f.count >= 9, f[0] == "P", let c = Int(f[3]), let st = Int(f[4]), let h = Int(f[5]), let t = Double(f[6]) else { return nil }
            return RadioPost(id: f[1], mine: f[2] == "1", channel: c, state: st, hops: h, at: Date(timeIntervalSince1970: t), who: f[7], text: f[8...].joined(separator: " "))
        }
    }

    var status: String {
        if mine { return ["Sending", "Sent", "Passed on by others", "No one passed it on"][min(max(state, 0), 3)] }
        return hops == 0 ? "Heard directly" : "\(hops) hop\(hops == 1 ? "" : "s") away"
    }
}

enum Invite {
    struct Found: Equatable { var net: Radio.Net; var channels: [Channel]; var preset: Int?; var slot: Int? }

    static func read(_ raw: String) -> Found? {
        let s = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        guard let u = URLComponents(string: s), let scheme = u.scheme?.lowercased() else { return nil }
        if scheme == "meshcore", u.host == "channel", u.path == "/add" {
            func q(_ n: String) -> String? { u.queryItems?.first { $0.name == n }?.value?.replacingOccurrences(of: "+", with: " ") }
            guard let name = q("name").map({ Talk.clean($0, most: 32) }), !name.isEmpty, let k = q("secret").flatMap(Data.init(hex:)), k.count == 16 || k.count == 32 else { return nil }
            return Found(net: .core, channels: [Channel(name: name, key: k)])
        }
        guard scheme == "https", ["meshtastic.org", "www.meshtastic.org"].contains(u.host?.lowercased()), u.path.hasPrefix("/e"), let f = u.fragment, let d = Data(web64: String(f.prefix { $0 != "?" })) else { return nil }
        var out = Found(net: .tastic, channels: [])
        guard let top = Proto.read(d) else { return nil }
        for (n, v) in top {
            guard case .bytes(let b) = v, let inner = Proto.read(b) else { continue }
            if n == 1 {
                var c = Channel(name: "", key: Data())
                for (k, w) in inner { if case .bytes(let x) = w { if k == 2 { c.key = x }; if k == 3 { c.name = Talk.clean(String(decoding: x, as: UTF8.self), most: 11) } } }
                if c.key.count > 1, c.key.count < 16 { c.key += Data(count: 16 - c.key.count) }
                if c.key.count > 16, c.key.count < 32 { c.key += Data(count: 32 - c.key.count) }
                guard c.key.count <= 32 else { return nil }
                out.channels.append(c)
            }
            if n == 2 {
                var preset = 0, slot = 0, uses = false
                for (k, w) in inner { if case .number(let x) = w { if k == 1 { uses = x != 0 }; if k == 2 { preset = Int(clamping: x) }; if k == 11 { slot = Int(clamping: x) } } }
                if uses, Radio.presets.contains(where: { $0.0 == preset }) { out.preset = preset; out.slot = slot }
            }
        }
        return out.channels.isEmpty ? nil : out
    }

    static func link(_ c: Channel, _ r: Radio) -> URL? {
        if r.net == .core {
            var u = URLComponents()
            u.scheme = "meshcore"; u.host = "channel"; u.path = "/add"
            u.queryItems = [.init(name: "name", value: c.name), .init(name: "secret", value: c.key.map { String(format: "%02x", $0) }.joined())]
            return u.url
        }
        let ch = Proto.field(2, c.key) + (c.name.isEmpty ? Data() : Proto.field(3, Data(c.name.utf8)))
        var lora = Proto.field(1, 1)
        if r.preset != 0 { lora += Proto.field(2, UInt64(r.preset)) }
        lora += Proto.field(7, 1) + Proto.field(8, 3) + Proto.field(9, 1)
        if r.tunedSlot != 0 { lora += Proto.field(11, UInt64(r.tunedSlot)) }
        return URL(string: "https://meshtastic.org/e/?add=true#" + (Proto.field(1, ch) + Proto.field(2, lora)).web64)
    }
}

extension Radio {
    var tunedSlot: Int {
        if slot > 0 { return slot }
        var h: UInt32 = 5381
        for b in (channels[.tastic]?.first).map(title)?.utf8 ?? presetName.utf8 { h = h &* 33 &+ UInt32(b) }
        return Int(h % UInt32(slots)) + 1
    }
}

enum Proto {
    enum Value: Equatable { case number(UInt64), bytes(Data) }

    static func read(_ data: Data) -> [(Int, Value)]? {
        let b = [UInt8](data)
        var i = 0, out: [(Int, Value)] = []
        func number() -> UInt64? {
            var v: UInt64 = 0
            for s in stride(from: 0, to: 64, by: 7) {
                guard i < b.count else { return nil }
                let c = b[i]; i += 1
                v |= UInt64(c & 127) << UInt64(s)
                if c & 128 == 0 { return v }
            }
            return nil
        }
        while i < b.count {
            guard let k = number(), k >> 3 > 0, k >> 3 < 100_000 else { return nil }
            switch k & 7 {
            case 0: guard let v = number() else { return nil }; out.append((Int(k >> 3), .number(v)))
            case 2:
                guard let n = number(), n <= UInt64(b.count - i) else { return nil }
                out.append((Int(k >> 3), .bytes(Data(b[i ..< i + Int(n)])))); i += Int(n)
            case 1: guard b.count - i >= 8 else { return nil }; i += 8
            case 5: guard b.count - i >= 4 else { return nil }; i += 4
            default: return nil
            }
        }
        return out
    }

    static func number(_ n: UInt64) -> Data { var v = n, d = Data(); while v > 127 { d.append(UInt8(v & 127) | 128); v >>= 7 }; d.append(UInt8(v)); return d }
    static func field(_ n: Int, _ v: UInt64) -> Data { number(UInt64(n) << 3) + number(v) }
    static func field(_ n: Int, _ d: Data) -> Data { number(UInt64(n) << 3 | 2) + number(UInt64(d.count)) + d }
}

extension Data {
    init?(hex s: String) {
        let c = Array(s.utf8)
        guard c.count % 2 == 0 else { return nil }
        func v(_ x: UInt8) -> UInt8? { switch x { case 48...57: x - 48; case 97...102: x - 87; case 65...70: x - 55; default: nil } }
        self.init()
        for i in stride(from: 0, to: c.count, by: 2) { guard let a = v(c[i]), let b = v(c[i + 1]) else { return nil }; append(a << 4 | b) }
    }

    init?(web64 s: String) {
        var t = s.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/").filter { $0 != "=" }
        t += String(repeating: "=", count: (4 - t.count % 4) % 4)
        self.init(base64Encoded: t)
    }

    var web64: String { base64EncodedString().replacingOccurrences(of: "+", with: "-").replacingOccurrences(of: "/", with: "_").replacingOccurrences(of: "=", with: "") }

    init?(key s: String) {
        let t = s.trimmingCharacters(in: .whitespacesAndNewlines)
        if let h = Data(hex: t), h.count == 16 || h.count == 32 { self = h; return }
        guard let b = Data(web64: t), [1, 16, 32].contains(b.count) else { return nil }
        self = b
    }
}
