import XCTest
@testable import Ommatidion

final class TalkTests: XCTestCase {
    let forecast = Forecast(at: .now, clock: 1427, place: "Harbor\tCity", temp: -3, feels: -10, code: 73, wind: 12, damp: 81, metric: false,
                            hours: (0..<12).map { .init(hour: (15 + $0) % 24, temp: 30 - $0, code: 61, rain: $0 * 9) },
                            days: (0..<6).map { .init(weekday: $0, high: 40 + $0, low: 20 - $0 * 5, code: $0, rain: 10) })
    let events = [Event(month: 12, day: 29, weekday: 2, from: 900, to: 960, what: "Team\ncall 😀 señor", place: "Room 4"),
                  Event(month: 12, day: 31, weekday: 4, from: -1, to: -1, what: "Holiday", place: "")]

    func testGolden() throws {
        let long = Data((0..<1000).map { UInt8($0 % 251) })
        let all = [Talk.Message(kind: .hi, load: Data("1".utf8)), .init(kind: .weather, load: Data(forecast.text.utf8)),
                   .init(kind: .days, load: Data(Event.text(events).utf8)), Talk.no(to: .askDays, .notAllowed), Talk.body(id: 7, status: 200, long)]
        let made = all.flatMap { Talk.pieces($0, room: 182) }.map { $0.map { String(format: "%02x", $0) }.joined() + "\n" }.joined()
        let f = try XCTUnwrap(Bundle(for: Self.self).url(forResource: "talk", withExtension: "txt"))
        let kept = try String(contentsOf: f, encoding: .utf8).replacingOccurrences(of: "\r", with: "")
        if made != kept { print("GOLDEN\n\(made)END") }
        XCTAssertEqual(made, kept)
    }

    func testMap() async throws {
        for bad in ["", "14/1", "14/1/x", "9/1/1", "14/16384/0", "14/-1/0", "14/1/1/1"] { XCTAssertNil(Atlas.valid(bad), bad) }
        for (a, b) in [("North Upper Wacker Drive", "N Upper Wacker Dr"), ("North Street", "North St"), ("Broadway", "Broadway"), ("Main Street West", "Main St W"), ("Court Street", "Court St"), ("Avenue of the States", "Avenue of the States")] { XCTAssertEqual(MapTile.brief(a), b) }
        XCTAssertNil(MapTile.slim(Data([255, 255, 255])))
        XCTAssertEqual(MapTile.slim(Data()), MapTile.empty)
        XCTAssertEqual(MapTile.thin([[0, 0], [5, 1], [10, 0], [10, 10]], 3), [[0, 0], [10, 0], [10, 10]])
        let known = try Data(contentsOf: XCTUnwrap(Bundle(for: Self.self).url(forResource: "town-14", withExtension: "map")))
        XCTAssertEqual(known.prefix(3), MapTile.empty)
        let live = try await Atlas.square("14/4203/6089")
        XCTAssertEqual(live.prefix(3), MapTile.empty)
        XCTAssertGreaterThan(live.count, known.count / 2)
        XCTAssertLessThanOrEqual(live.count, MapTile.most)
        for _ in 0 ..< 20000 { _ = MapTile.slim(Data((0 ..< Int.random(in: 0 ... 60)).map { _ in UInt8.random(in: 0 ... 255) })) }
    }

    func testRadio() throws {
        var r = Radio()
        r.name = "Mara"
        r.channels = [.tastic: [.init(name: "", key: Data([1])), .secret("Hikers", net: .tastic)], .core: [.init(name: "Public", key: Channel.corePublic), .hashtag("#Test")]]
        XCTAssertEqual(r.channels[.core]?[1].key, Data(hex: "9cd8fcf22a47333b591d96a2b848b73f"))
        let back = try XCTUnwrap(Radio(r.text + "S\t2\t9\t1\t906875\n"))
        XCTAssertTrue(back.same(r))
        XCTAssertEqual(back.tuned, 906875)
        XCTAssertEqual(r.tunedSlot, 20)
        XCTAssertTrue(r.channels[.tastic]![0].isOpen(.tastic))
        XCTAssertFalse(r.channels[.tastic]![1].isOpen(.tastic))
        let same = "R\t1\t1\t4\t0\t910525\t625\t7\t5\tMara\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\nC\t1\t#test\t9cd8fcf22a47333b591d96a2b848b73f\n"
        XCTAssertEqual(Radio(same)?.text, same)
        XCTAssertNil(Radio("nonsense"))
        for n in Radio.Net.allCases {
            r.net = n
            for c in r.here {
                let f = try XCTUnwrap(Invite.read(try XCTUnwrap(Invite.link(c, r)).absoluteString))
                XCTAssertEqual(f.channels, [c])
                XCTAssertEqual(f.net, n)
                if n == .tastic { XCTAssertEqual(f.preset, 0); XCTAssertEqual(f.slot, 20) }
            }
        }
        let known = try XCTUnwrap(Invite.read("https://meshtastic.org/e/#CgMSAQESBggBQANIAQ"))
        XCTAssertEqual(known.channels, [.init(name: "", key: Data([1]))])
        XCTAssertEqual(Invite.read("meshcore://channel/add?name=Public&secret=8b3387e9c5cdea6ac9e5edbaa115cd72")?.channels.first?.name, "Public")
        for bad in ["", "hello", "https://example.com/e/#CgMSAQE", "https://meshtastic.org/e/#%%%", "meshcore://channel/add?name=x&secret=12"] { XCTAssertNil(Invite.read(bad), bad) }
        XCTAssertEqual(Data(key: "AQ=="), Data([1]))
        XCTAssertEqual(Data(key: "izOH6cXN6mrJ5e26oRXNcg=="), Channel.corePublic)
        let p = RadioPost.read("P\t0000beef\t0\t1\t0\t2\t1767139200\tRidge\tGood morning\nbroken\n")
        XCTAssertEqual(p.count, 1)
        XCTAssertEqual(p.first?.status, "2 hops away")
        for _ in 0..<20000 { _ = Proto.read(Data((0..<Int.random(in: 0...40)).map { _ in UInt8.random(in: 0...255) })) }
    }

    func testJoin() {
        for size in [0, 1, 17, 18, 500, 6144] {
            let m = Talk.Message(kind: .fetch, id: 9, load: Data(repeating: 65, count: size))
            var j = Talk.Joiner()
            let got = Talk.pieces(m, room: 20).compactMap { j.add($0) }
            XCTAssertEqual(got, [m])
        }
        var j = Talk.Joiner()
        XCTAssertNil(j.add(Data([0x44, 1, 2, 65])))
        XCTAssertNil(j.add(Data([0x44])))
        for _ in 0..<20000 { _ = j.add(Data((0..<Int.random(in: 0...30)).map { _ in UInt8.random(in: 0...80) })) }
    }

    func testClean() {
        XCTAssertEqual(Talk.clean(" a\t b\n\u{1}c "), "a b c")
        XCTAssertLessThanOrEqual(Talk.clean(String(repeating: "é😀", count: 90)).utf8.count, 100)
        let big = Event(month: 1, day: 1, weekday: 0, from: 0, to: 1, what: String(repeating: "é", count: 300), place: String(repeating: "x", count: 900))
        XCTAssertLessThanOrEqual(Event.text(Array(repeating: big, count: 60)).utf8.count, Talk.most)
    }

    func testDays() {
        var cal = Calendar(identifier: .gregorian)
        cal.timeZone = TimeZone(identifier: "America/New_York")!
        func at(_ d: Int, _ h: Int, _ m: Int = 0) -> Date { cal.date(from: DateComponents(year: 2026, month: 12, day: d, hour: h, minute: m))! }
        let l = Days.list([(at(30, 15), at(30, 16), false, "later", ""), (at(28, 9), at(31, 9), false, "trip", ""), (at(29, 22), at(30, 11), false, "night", ""),
                           (at(30, 8), at(30, 9), false, "gone", ""), (at(30, 23), at(31, 1), false, "late", ""), (at(31, 0), at(31, 23, 59), true, "holiday", "")], now: at(30, 10), cal: cal)
        XCTAssertEqual(l.map(\.what), ["trip", "night", "later", "late", "holiday"])
        XCTAssertEqual(l.map(\.from), [-1, 0, 900, 1380, -1])
        XCTAssertEqual(l.map(\.to), [-1, 660, 960, 1440, -1])
        XCTAssertEqual(l.map(\.weekday), [3, 3, 3, 3, 4])
    }

    @MainActor
    func testRealWeather() async throws {
        for metric in [false, true] {
            let (status, data) = try await Web.get(Sky.url(lat: 41.9, lon: -87.6, metric: metric))
            XCTAssertEqual(status, 200)
            let f = try Sky.read(data, place: "Chicago", metric: metric)
            print("FORECAST\n\(f.text)")
            XCTAssertEqual(f.hours.count, 12)
            XCTAssertEqual(f.days.count, 6)
        }
    }

    @MainActor
    func testFetch() async throws {
        let d = Desk()
        func ask(_ s: String) async -> Talk.Message? { await d.answer(.init(kind: .fetch, id: 5, load: Data(s.utf8))) }
        let ok = await ask("https://raw.githubusercontent.com/adromero/ommatidion/main/apps/index.txt")
        XCTAssertEqual(ok?.kind, .body)
        XCTAssertEqual(ok?.load.prefix(2), Data([200, 0]))
        let plain = await ask("http://example.com/")
        XCTAssertEqual(plain, Talk.no(to: .fetch, id: 5, .notAllowed))
        let missing = await ask("https://raw.githubusercontent.com/adromero/ommatidion/main/apps/none.lua")
        XCTAssertEqual(missing?.load.prefix(2), Data([148, 1]))
    }
}
