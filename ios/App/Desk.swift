import EventKit
import Foundation

enum Web {
    static let most = 65536
    static let session: URLSession = {
        let c = URLSessionConfiguration.ephemeral
        c.timeoutIntervalForRequest = 15
        c.httpShouldSetCookies = false
        c.httpAdditionalHeaders = ["User-Agent": "ommatidion"]
        return URLSession(configuration: c)
    }()

    static func get(_ url: URL) async throws -> (Int, Data) {
        guard url.scheme == "https" else { throw Talk.Refusal.notAllowed }
        do {
            let (bytes, r) = try await session.bytes(from: url)
            var data = Data()
            for try await b in bytes {
                data.append(b)
                if data.count > most { throw Talk.Refusal.tooBig }
            }
            return ((r as? HTTPURLResponse)?.statusCode ?? 0, data)
        } catch let e as Talk.Refusal { throw e } catch { throw Talk.Refusal.noInternet }
    }
}

enum Days {
    static let store = EKEventStore()
    static var allowed: Bool { EKEventStore.authorizationStatus(for: .event) == .fullAccess }

    static func next(now: Date = .now) throws -> [Event] {
        guard allowed else { throw Talk.Refusal.notAllowed }
        let cal = Calendar.current, today = cal.startOfDay(for: now)
        let end = cal.date(byAdding: .day, value: 7, to: today)!
        let found = store.events(matching: store.predicateForEvents(withStart: now, end: end, calendars: nil))
        return list(found.filter { e in
            e.status != .canceled && e.attendees?.first(where: \.isCurrentUser)?.participantStatus != .declined
        }.map { ($0.startDate, $0.endDate, $0.isAllDay, $0.title ?? "", $0.location ?? "") }, now: now, cal: cal)
    }

    static func list(_ all: [(Date, Date, Bool, String, String)], now: Date, cal: Calendar) -> [Event] {
        let today = cal.startOfDay(for: now)
        return all.filter { $0.1 > now }.map { start, end, whole, what, place -> (Date, Event) in
            let running = start < today, day = max(start, today), all = whole || (running && end >= cal.date(byAdding: .day, value: 1, to: today)!)
            let c = cal.dateComponents([.month, .day, .weekday, .hour, .minute], from: day)
            let e = cal.dateComponents([.hour, .minute], from: end)
            let same = cal.isDate(day, inSameDayAs: end)
            return (all ? cal.startOfDay(for: day) : day,
                    Event(month: c.month!, day: c.day!, weekday: c.weekday! - 1, from: all ? -1 : c.hour! * 60 + c.minute!,
                          to: all ? -1 : same ? e.hour! * 60 + e.minute! : 1440, what: what, place: place))
        }.sorted { ($0.0, $0.1.from) < ($1.0, $1.1.from) }.prefix(24).map(\.1)
    }
}

@MainActor
@Observable
final class Desk {
    let place = Place()
    private(set) var forecast: Forecast?
    private(set) var events: [Event] = []
    private(set) var weatherTrouble: Talk.Refusal?
    private(set) var tick = 0
    var metric: Bool { Locale.current.measurementSystem != .us }

    init() {
        place.changed = { [weak self] in
            self?.tick += 1
            Task { _ = try? await self?.weather() }
        }
    }

    func touch() { tick += 1 }

    @discardableResult
    func weather(fresh: Bool = false) async throws -> Forecast {
        if !fresh, let f = forecast, f.at.timeIntervalSinceNow > -900, f.metric == metric { return f }
        do {
            guard let s = await place.spot() else { throw place.status == .denied ? Talk.Refusal.notAllowed : .noPlace }
            let (status, data) = try await Web.get(Sky.url(lat: s.lat, lon: s.lon, metric: metric))
            guard status == 200, let f = try? Sky.read(data, place: s.name, metric: metric) else { throw Talk.Refusal.noInternet }
            forecast = f
            weatherTrouble = nil
            return f
        } catch let e as Talk.Refusal { weatherTrouble = e; throw e }
    }

    @discardableResult
    func days() throws -> [Event] {
        events = try Days.next()
        return events
    }

    func answer(_ m: Talk.Message) async -> Talk.Message? {
        do {
            switch m.kind {
            case .askWeather: return .init(kind: .weather, load: Data(try await weather().text.utf8))
            case .askDays: return .init(kind: .days, load: Data(Event.text(try days()).utf8))
            case .fetch:
                guard let s = String(data: m.load, encoding: .utf8) else { throw Talk.Refusal.notAllowed }
                if s == "here:" {
                    guard let l = await place.here() else { throw Talk.Refusal.noPlace }
                    return Talk.body(id: m.id, status: 200, Data(String(format: "%.5f %.5f", l.coordinate.latitude, l.coordinate.longitude).utf8))
                }
                if s.hasPrefix("map:") { return Talk.body(id: m.id, status: 200, try await Atlas.square(String(s.dropFirst(4)))) }
                guard let u = URL(string: s) else { throw Talk.Refusal.notAllowed }
                let (status, data) = try await Web.get(u)
                return Talk.body(id: m.id, status: status, data)
            default: return nil
            }
        } catch { return Talk.no(to: m.kind, id: m.id, error as? Talk.Refusal ?? .noInternet) }
    }
}
