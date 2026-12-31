import Foundation

enum Talk {
    static let version = 1
    static let most = 6144
    static let head = 3

    enum Kind: UInt8 {
        case hi = 0x01, weather, days, body, no, look, set, say
        case hello = 0x41, askWeather, askDays, fetch, radio, posts
    }

    enum Refusal: UInt8, Error {
        case notAllowed = 1, noInternet, tooBig, noPlace
    }

    struct Message: Equatable {
        var kind: Kind
        var id: UInt8 = 0
        var load = Data()
    }

    static func pieces(_ m: Message, room: Int) -> [Data] {
        let step = max(1, room - head)
        var out: [Data] = []
        var at = 0
        repeat {
            let end = min(at + step, m.load.count)
            let flags: UInt8 = (at == 0 ? 1 : 0) | (end == m.load.count ? 2 : 0)
            out.append(Data([m.kind.rawValue, m.id, flags]) + m.load.dropFirst(at).prefix(end - at))
            at = end
        } while at < m.load.count
        return out
    }

    struct Joiner {
        private var open: Message?

        mutating func add(_ piece: Data) -> Message? {
            let b = Data(piece)
            guard b.count >= Talk.head, let kind = Kind(rawValue: b[0]) else { open = nil; return nil }
            if b[2] & 1 != 0 { open = Message(kind: kind, id: b[1]) }
            guard var m = open, m.kind == kind, m.id == b[1], m.load.count + b.count - Talk.head <= Talk.most else { open = nil; return nil }
            m.load += b.dropFirst(Talk.head)
            open = m
            guard b[2] & 2 != 0 else { return nil }
            open = nil
            return m
        }
    }

    static func no(to kind: Kind, id: UInt8 = 0, _ why: Refusal) -> Message {
        Message(kind: .no, id: id, load: Data([kind.rawValue, why.rawValue]))
    }

    static func body(id: UInt8, status: Int, _ data: Data) -> Message {
        var load = Data()
        withUnsafeBytes(of: UInt16(clamping: status).littleEndian) { load.append(contentsOf: $0) }
        withUnsafeBytes(of: UInt32(data.count).littleEndian) { load.append(contentsOf: $0) }
        return Message(kind: .body, id: id, load: load + data)
    }

    static func clean(_ s: String, most: Int = 100) -> String {
        let flat = s.split(whereSeparator: { $0.isWhitespace || $0.isNewline }).joined(separator: " ")
        var out = ""
        for c in flat where !c.unicodeScalars.contains(where: { $0.value < 32 }) {
            if out.utf8.count + c.utf8.count > most { break }
            out.append(c)
        }
        return out
    }
}

struct Forecast: Equatable, Codable {
    struct Hour: Equatable, Codable { var hour, temp, code, rain: Int }
    struct Day: Equatable, Codable { var weekday, high, low, code, rain: Int }
    var at: Date
    var clock: Int
    var place: String
    var temp, feels, code, wind, damp: Int
    var metric: Bool
    var hours: [Hour]
    var days: [Day]

    var text: String {
        var l = [["N", "\(clock)", Talk.clean(place, most: 60), "\(temp)", "\(feels)", "\(code)", "\(wind)", "\(damp)", metric ? "C" : "F"]]
        l += hours.prefix(12).map { ["H", "\($0.hour)", "\($0.temp)", "\($0.code)", "\($0.rain)"] }
        l += days.prefix(6).map { ["D", "\($0.weekday)", "\($0.high)", "\($0.low)", "\($0.code)", "\($0.rain)"] }
        return l.map { $0.joined(separator: "\t") + "\n" }.joined()
    }
}

struct Event: Equatable, Identifiable {
    var month, day, weekday, from, to: Int
    var what, place: String
    var id: String { "\(month)-\(day)-\(from)-\(what)" }

    static func text(_ all: [Event]) -> String {
        var out = ""
        for e in all.prefix(24) {
            let l = ["E", "\(e.month)", "\(e.day)", "\(e.weekday)", "\(e.from)", "\(e.to)", Talk.clean(e.what), Talk.clean(e.place)].joined(separator: "\t") + "\n"
            if out.utf8.count + l.utf8.count > Talk.most { break }
            out += l
        }
        return out
    }
}
