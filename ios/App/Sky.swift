import CoreLocation
import Foundation
import MapKit

@MainActor
final class Place: NSObject, CLLocationManagerDelegate {
    private let manager = CLLocationManager()
    private var waiting: [CheckedContinuation<CLLocation?, Never>] = []
    var changed: () -> Void = {}

    struct Spot: Codable, Equatable { var lat, lon: Double; var name: String; var at: Date }

    private(set) var last: Spot? {
        didSet { UserDefaults.standard.set(try? JSONEncoder().encode(last), forKey: "spot") }
    }

    override init() {
        super.init()
        if let d = UserDefaults.standard.data(forKey: "spot") { last = try? JSONDecoder().decode(Spot.self, from: d) }
        manager.delegate = self
        manager.desiredAccuracy = kCLLocationAccuracyKilometer
        watchMoves()
    }

    var status: CLAuthorizationStatus { manager.authorizationStatus }
    func ask() { status == .notDetermined ? manager.requestWhenInUseAuthorization() : manager.requestAlwaysAuthorization() }
    static func coarse(_ x: Double) -> Double { (x * 10).rounded() / 10 }

    private func watchMoves() {
        if status == .authorizedAlways { manager.startMonitoringSignificantLocationChanges() }
    }

    func spot() async -> Spot? {
        guard status == .authorizedAlways || status == .authorizedWhenInUse else { return last }
        if let l = last, l.at.timeIntervalSinceNow > -600 { return l }
        if let found = await find() { await keep(found) }
        return last
    }

    func here() async -> CLLocation? {
        guard status == .authorizedAlways || status == .authorizedWhenInUse else { return nil }
        if let l = manager.location, l.timestamp.timeIntervalSinceNow > -300 { return l }
        manager.desiredAccuracy = kCLLocationAccuracyHundredMeters
        defer { manager.desiredAccuracy = kCLLocationAccuracyKilometer }
        return await find()
    }

    private func find() async -> CLLocation? {
        await withCheckedContinuation { c in
            waiting.append(c)
            if waiting.count == 1 {
                manager.requestLocation()
                Task { [weak self] in
                    try? await Task.sleep(for: .seconds(6))
                    self?.finish(nil)
                }
            }
        }
    }

    private func keep(_ l: CLLocation) async {
        let lat = Self.coarse(l.coordinate.latitude), lon = Self.coarse(l.coordinate.longitude)
        var name = last?.lat == lat && last?.lon == lon ? last?.name ?? "" : ""
        if let r = MKReverseGeocodingRequest(location: l), let m = try? await r.mapItems.first { name = m.addressRepresentations?.cityName ?? name }
        last = Spot(lat: lat, lon: lon, name: name, at: .now)
    }

    private func finish(_ l: CLLocation?) {
        let w = waiting
        waiting = []
        w.forEach { $0.resume(returning: l) }
    }

    nonisolated func locationManager(_ m: CLLocationManager, didUpdateLocations l: [CLLocation]) {
        Task { @MainActor in
            if waiting.isEmpty, let x = l.last { await keep(x) } else { finish(l.last) }
        }
    }
    nonisolated func locationManager(_ m: CLLocationManager, didFailWithError error: Error) { Task { @MainActor in finish(nil) } }
    nonisolated func locationManagerDidChangeAuthorization(_ m: CLLocationManager) {
        Task { @MainActor in watchMoves(); changed() }
    }
}

enum Sky {
    struct Answer: Decodable {
        struct Now: Decodable { var time: String; var temperature_2m, apparent_temperature, wind_speed_10m, relative_humidity_2m: Double; var weather_code: Int }
        struct Hourly: Decodable { var time: [String]; var temperature_2m: [Double?]; var weather_code, precipitation_probability: [Int?] }
        struct Daily: Decodable { var time: [String]; var temperature_2m_max, temperature_2m_min: [Double?]; var weather_code, precipitation_probability_max: [Int?] }
        var current: Now
        var hourly: Hourly
        var daily: Daily
    }

    static func url(lat: Double, lon: Double, metric: Bool) -> URL {
        var c = URLComponents(string: "https://api.open-meteo.com/v1/forecast")!
        c.queryItems = [
            "latitude": String(format: "%.1f", lat), "longitude": String(format: "%.1f", lon),
            "current": "temperature_2m,apparent_temperature,weather_code,wind_speed_10m,relative_humidity_2m",
            "hourly": "temperature_2m,weather_code,precipitation_probability",
            "daily": "weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max",
            "temperature_unit": metric ? "celsius" : "fahrenheit", "wind_speed_unit": metric ? "kmh" : "mph",
            "timezone": "auto", "forecast_days": "6", "forecast_hours": "13",
        ].sorted { $0.key < $1.key }.map { URLQueryItem(name: $0.key, value: $0.value) }
        return c.url!
    }

    static func read(_ data: Data, place: String, metric: Bool) throws -> Forecast {
        let a = try JSONDecoder().decode(Answer.self, from: data)
        func hhmm(_ s: String) -> Int { Int(s.suffix(5).replacingOccurrences(of: ":", with: "")) ?? 0 }
        func r(_ x: Double) -> Int { Int(x.rounded()) }
        var cal = Calendar(identifier: .gregorian)
        cal.timeZone = .gmt
        let iso = ISO8601DateFormatter()
        iso.formatOptions = [.withFullDate]
        let h = a.hourly, d = a.daily
        let hours: [Forecast.Hour] = zip(h.time.indices, h.time).compactMap { i, t in
            guard t > a.current.time, i < h.temperature_2m.count, i < h.weather_code.count, let temp = h.temperature_2m[i] else { return nil }
            return .init(hour: hhmm(t) / 100, temp: r(temp), code: h.weather_code[i] ?? 0, rain: i < h.precipitation_probability.count ? h.precipitation_probability[i] ?? 0 : 0)
        }
        let days: [Forecast.Day] = zip(d.time.indices, d.time).compactMap { i, t in
            guard let date = iso.date(from: t), i < d.temperature_2m_max.count, i < d.temperature_2m_min.count, let hi = d.temperature_2m_max[i], let lo = d.temperature_2m_min[i] else { return nil }
            return .init(weekday: cal.component(.weekday, from: date) - 1, high: r(hi), low: r(lo), code: i < d.weather_code.count ? d.weather_code[i] ?? 0 : 0, rain: i < d.precipitation_probability_max.count ? d.precipitation_probability_max[i] ?? 0 : 0)
        }
        return Forecast(at: .now, clock: hhmm(a.current.time), place: place, temp: r(a.current.temperature_2m), feels: r(a.current.apparent_temperature),
                        code: a.current.weather_code, wind: r(a.current.wind_speed_10m), damp: r(a.current.relative_humidity_2m), metric: metric,
                        hours: Array(hours.prefix(12)), days: Array(days.prefix(6)))
    }

    static func words(_ c: Int) -> String {
        switch c {
        case 0: "Clear"
        case 1: "Fair"
        case 2: "Clouds"
        case 3: "Overcast"
        case ...48: "Fog"
        case ...57: "Drizzle"
        case ...67: "Rain"
        case ...77: "Snow"
        case ...82: "Showers"
        case ...86: "Snow"
        default: "Storm"
        }
    }
}
