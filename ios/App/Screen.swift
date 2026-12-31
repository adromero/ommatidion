import EventKit
import SwiftUI

@main
struct OmmatidionApp: App {
    @State private var desk: Desk
    @State private var watch: Watch
    @Environment(\.scenePhase) private var phase

    init() {
        let d = Desk()
        _desk = State(initialValue: d)
        _watch = State(initialValue: Watch(desk: d))
    }

    var body: some Scene {
        WindowGroup { Screen(desk: desk, watch: watch) }
            .onChange(of: phase) { _, p in
                guard p == .active else { return }
                desk.touch()
                watch.look()
                Task { _ = try? await desk.weather(); _ = try? desk.days() }
            }
    }
}

enum Ink {
    static let back = Color(hex: 0x050908), panel = Color(hex: 0x13231F), pale = Color(hex: 0xCFDCCB), green = Color(hex: 0x6FB98C)
    static let blue = Color(hex: 0x6F9FCC), red = Color(hex: 0xD9604A), amber = Color(hex: 0xCC8E35)
}

extension Color {
    init(hex: UInt32) { self.init(red: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255) }
}

struct Panel<Content: View>: View {
    let title: String, color: Color
    @ViewBuilder let content: Content

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(title.uppercased()).font(.system(.headline, design: .monospaced)).foregroundStyle(color)
            Rectangle().fill(color).frame(height: 2)
            content
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(16)
        .background(Ink.panel, in: .rect(cornerRadius: 14))
    }
}

struct Key: View {
    let label: String, color: Color
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(label).font(.system(.body, design: .monospaced).weight(.semibold)).foregroundStyle(Ink.back)
                .frame(maxWidth: .infinity, minHeight: 48).background(color, in: .rect(cornerRadius: 8))
        }.buttonStyle(.plain)
    }
}

struct Screen: View {
    let desk: Desk
    let watch: Watch
    @Environment(\.openURL) private var open

    var body: some View {
        let _ = desk.tick
        NavigationStack { home }.tint(Ink.green)
    }

    private var home: some View {
        ScrollView {
            VStack(spacing: 16) {
                watchPanel
                radioPanel
                weatherPanel
                daysPanel
                Group {
                    Link("Weather by Open-Meteo.com", destination: URL(string: "https://open-meteo.com/")!)
                    Link("Maps: OpenFreeMap © OpenMapTiles, data from OpenStreetMap", destination: URL(string: "https://www.openstreetmap.org/copyright")!)
                }
                .font(.footnote).foregroundStyle(Ink.pale.opacity(0.7))
            }
            .frame(maxWidth: 560)
            .padding()
            .frame(maxWidth: .infinity)
        }
        .foregroundStyle(Ink.pale)
        .background(Ink.back)
        .refreshable { _ = try? await desk.weather(fresh: true); _ = try? desk.days(); watch.look(); watch.push(weather: true) }
    }

    private var word: (String, String) {
        switch watch.state {
        case .off: ("Bluetooth is off", "Turn it on to reach the watch.")
        case .notAllowed: ("Bluetooth not allowed", "Allow it in Settings.")
        case .looking: ("Looking for the watch", "Wake the watch and keep it close.")
        case .joining: ("Waiting for the watch", "It joins by itself when it is close.")
        case .old: ("Watch needs an update", "This app needs version 0.5.0 or newer on the watch.")
        case .joined: ("Joined", watch.lastAsk.isEmpty ? "Ready for the watch." : "Last asked for \(watch.lastAsk).")
        }
    }

    private var watchPanel: some View {
        Panel(title: "Watch", color: Ink.green) {
            Text(word.0).font(.title2.weight(.semibold))
            Text(word.1).foregroundStyle(Ink.pale.opacity(0.8))
            if watch.state == .joined, watch.battery >= 0 {
                LabeledContent("Battery", value: "\(watch.battery)%")
                LabeledContent("Version", value: watch.version)
            }
            if watch.state == .notAllowed { Key(label: "Open Settings", color: Ink.green) { settings() } }
        }
    }

    private var radioPanel: some View {
        Panel(title: "Radio", color: Ink.red) {
            Text("Text nearby Meshtastic or MeshCore radios through the watch, and choose its channels.")
            NavigationLink { RadioScreen(watch: watch) } label: {
                Text("Open radio").font(.system(.body, design: .monospaced).weight(.semibold)).foregroundStyle(Ink.back)
                    .frame(maxWidth: .infinity, minHeight: 48).background(Ink.red, in: .rect(cornerRadius: 8))
            }.buttonStyle(.plain)
        }
    }

    private var weatherPanel: some View {
        Panel(title: "Weather", color: Ink.blue) {
            if let f = desk.forecast {
                HStack(alignment: .firstTextBaseline) {
                    Text("\(f.temp)°").font(.system(size: 52, weight: .medium, design: .monospaced))
                    VStack(alignment: .leading) {
                        Text(Sky.words(f.code)).font(.title3)
                        Text(f.place.isEmpty ? "Feels like \(f.feels)°" : "\(f.place). Feels like \(f.feels)°").foregroundStyle(Ink.pale.opacity(0.8))
                    }
                }
            }
            switch desk.place.status {
            case .notDetermined:
                Text("The watch shows the weather where your phone is. The weather service gets an area of about 10 km, never your exact position.")
                Key(label: "Allow location", color: Ink.blue) { desk.place.ask() }
            case .denied, .restricted:
                Text("Location is off for this app.")
                Key(label: "Open Settings", color: Ink.blue) { settings() }
            case .authorizedWhenInUse:
                Text("The place updates when you open this app. Allow it always to keep the weather right while you travel.").font(.subheadline).foregroundStyle(Ink.pale.opacity(0.8))
                Key(label: "Allow always", color: Ink.blue) { desk.place.ask() }
            default: EmptyView()
            }
            if let t = desk.weatherTrouble, t == .noInternet { Text("No answer from the weather service.").foregroundStyle(Ink.red) }
        }
    }

    private var daysPanel: some View {
        Panel(title: "Calendar", color: Ink.amber) {
            switch EKEventStore.authorizationStatus(for: .event) {
            case .fullAccess:
                if desk.events.isEmpty { Text("Nothing planned for 7 days.") }
                ForEach(Array(desk.events.prefix(5).enumerated()), id: \.offset) { _, e in
                    HStack {
                        Text(e.what.isEmpty ? "Busy" : e.what).lineLimit(1)
                        Spacer()
                        Text(when(e)).font(.system(.subheadline, design: .monospaced)).foregroundStyle(Ink.amber)
                    }
                }
            case .notDetermined:
                Text("Your next 7 days on the watch. Events go to the watch and nowhere else.")
                Key(label: "Allow calendar", color: Ink.amber) {
                    Task {
                        _ = try? await Days.store.requestFullAccessToEvents()
                        _ = try? desk.days()
                        desk.touch()
                        watch.push(weather: false)
                    }
                }
            default:
                Text("Full calendar access is off for this app.")
                Key(label: "Open Settings", color: Ink.amber) { settings() }
            }
        }
    }

    private func when(_ e: Event) -> String {
        let day = Calendar.current.shortWeekdaySymbols[e.weekday]
        guard e.from >= 0, let t = Calendar.current.date(bySettingHour: e.from / 60, minute: e.from % 60, second: 0, of: .now) else { return day }
        return "\(day) \(t.formatted(date: .omitted, time: .shortened))"
    }

    private func settings() { if let u = URL(string: UIApplication.openSettingsURLString) { open(u) } }
}
