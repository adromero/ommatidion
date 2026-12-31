import Foundation

struct MapTile {
    enum Line: UInt8, CaseIterable { case water, river, rail, street, main, primary, motorway, name }
    struct Shape { var kind: Line; var name = ""; var parts: [[SIMD2<Int32>]] }

    static let most = 60000
    static let empty = Data([0x4f, 0x4d, 1])

    static func slim(_ raw: Data) -> Data? {
        guard let shapes = read([UInt8](raw)) else { return nil }
        for (fold, floor) in [(3, Line.street), (6, .street), (10, .street), (10, .main), (20, .primary), (40, .motorway)] {
            let out = write(shapes.filter { $0.kind == .name || $0.kind.rawValue >= floor.rawValue || $0.kind == .water }, fold: Float(fold))
            if out.count <= most { return out }
        }
        return nil
    }

    static func write(_ shapes: [Shape], fold: Float) -> Data {
        var out = empty
        func number(_ v: UInt32) { var v = v; while v > 127 { out.append(UInt8(v & 127) | 128); v >>= 7 }; out.append(UInt8(v)) }
        func signed(_ v: Int32) { number(UInt32(bitPattern: (v << 1) ^ (v >> 31))) }
        for s in shapes.sorted(by: { $0.kind.rawValue < $1.kind.rawValue }) {
            let closed = s.kind == .water
            let parts = s.parts.map { thin($0, s.kind == .name ? max(16, fold) : fold) }.filter { closed ? $0.count > 2 && big($0) : $0.count > 1 }
            if parts.isEmpty { continue }
            let name = Data(Talk.clean(s.name, most: 40).utf8)
            if s.kind == .name && name.isEmpty { continue }
            out.append(s.kind.rawValue)
            if s.kind == .name { out.append(UInt8(name.count)); out += name }
            number(UInt32(parts.count))
            for p in parts {
                number(UInt32(p.count))
                var at = SIMD2<Int32>(0, 0)
                for q in p { signed(q.x - at.x); signed(q.y - at.y); at = q }
            }
        }
        return out
    }

    private static func big(_ p: [SIMD2<Int32>]) -> Bool {
        let x = p.map(\.x), y = p.map(\.y)
        return x.max()! - x.min()! > 24 || y.max()! - y.min()! > 24
    }

    static func thin(_ p: [SIMD2<Int32>], _ fold: Float) -> [SIMD2<Int32>] {
        guard p.count > 2 else { return p.count == 2 && p[0] == p[1] ? [] : p }
        var keep = [Bool](repeating: false, count: p.count), jobs = [(0, p.count - 1)]
        keep[0] = true
        keep[p.count - 1] = true
        while let (a, b) = jobs.popLast() {
            guard b - a > 1 else { continue }
            let o = SIMD2<Float>(p[a]), d = SIMD2<Float>(p[b]) - o, l = (d * d).sum()
            var far: Float = -1, at = a
            for i in a + 1 ..< b {
                let v = SIMD2<Float>(p[i]) - o, t = l > 0 ? min(1, max(0, (v * d).sum() / l)) : 0, e = v - d * t, q = (e * e).sum()
                if q > far { far = q; at = i }
            }
            if far > fold * fold { keep[at] = true; jobs.append((a, at)); jobs.append((at, b)) }
        }
        return zip(p, keep).filter(\.1).map(\.0)
    }

    private struct Reader {
        let b: [UInt8]
        var i: Int, end: Int

        mutating func number() -> UInt64? {
            var v: UInt64 = 0, s: UInt64 = 0
            while i < end, s < 64 {
                let c = b[i]
                i += 1
                v |= UInt64(c & 127) << s
                if c & 128 == 0 { return v }
                s += 7
            }
            return nil
        }

        mutating func part() -> Reader? {
            guard let n = number(), n <= UInt64(end - i) else { return nil }
            let r = Reader(b: b, i: i, end: i + Int(n))
            i += Int(n)
            return r
        }

        mutating func skip(_ wire: UInt64) -> Bool {
            switch wire {
            case 0: return number() != nil
            case 1: i += 8
            case 2: return part() != nil
            case 5: i += 4
            default: return false
            }
            return i <= end
        }

        var text: String { String(decoding: b[i ..< end], as: UTF8.self) }
    }

    static func read(_ raw: [UInt8]) -> [Shape]? {
        var r = Reader(b: raw, i: 0, end: raw.count), out: [Shape] = []
        while r.i < r.end {
            guard let k = r.number() else { return nil }
            if k == 3 << 3 | 2 { guard let l = r.part(), layer(l, &out) else { return nil } } else if !r.skip(k & 7) { return nil }
        }
        return out
    }

    private static func layer(_ whole: Reader, _ out: inout [Shape]) -> Bool {
        var r = whole, name = "", extent: Int32 = 4096, keys: [String] = [], values: [String] = [], features: [Reader] = []
        while r.i < r.end {
            guard let k = r.number() else { return false }
            switch k {
            case 1 << 3 | 2: guard let t = r.part() else { return false }; name = t.text; if !["water", "waterway", "transportation", "transportation_name"].contains(name) { return true }
            case 2 << 3 | 2: guard let t = r.part() else { return false }; features.append(t)
            case 3 << 3 | 2: guard let t = r.part() else { return false }; keys.append(t.text)
            case 4 << 3 | 2:
                guard var t = r.part() else { return false }
                var s = ""
                while t.i < t.end { guard let w = t.number() else { return false }; if w == 1 << 3 | 2 { guard let p = t.part() else { return false }; s = p.text } else if !t.skip(w & 7) { return false } }
                values.append(s)
            case 5 << 3: guard let n = r.number(), n > 0, n < 1 << 20 else { return false }; extent = Int32(n)
            default: if !r.skip(k & 7) { return false }
            }
        }
        for f in features {
            var f = f, tags: [String: String] = [:], shape: Reader?
            while f.i < f.end {
                guard let k = f.number() else { return false }
                if k == 2 << 3 | 2 {
                    guard var t = f.part() else { return false }
                    while t.i < t.end { guard let a = t.number(), let b = t.number() else { return false }; if a < keys.count, b < values.count { tags[keys[Int(a)]] = values[Int(b)] } }
                } else if k == 4 << 3 | 2 { shape = f.part() } else if !f.skip(k & 7) { return false }
            }
            guard let shape, let (kind, label) = sort(name, tags) else { continue }
            guard let parts = lines(shape, closed: kind == .water, extent: extent) else { return false }
            out.append(Shape(kind: kind, name: label, parts: parts))
        }
        return true
    }

    private static func sort(_ layer: String, _ t: [String: String]) -> (Line, String)? {
        let c = t["class"] ?? ""
        switch layer {
        case "water": return (.water, "")
        case "waterway": return ["river", "canal"].contains(c) ? (.river, "") : nil
        default:
            let kind: Line? = switch c {
            case "motorway": .motorway
            case "trunk", "primary": .primary
            case "secondary", "tertiary": .main
            case "minor", "raceway", "busway": .street
            case "rail" where ["rail", "", "light_rail"].contains(t["subclass"] ?? ""): .rail
            default: nil
            }
            guard let kind else { return nil }
            if layer == "transportation" { return (kind, "") }
            if kind == .rail { return nil }
            let ref = t["ref"] ?? "", name = t["name:latin"] ?? t["name"] ?? ""
            let net = ["us-interstate": "I-", "us-highway": "US ", "us-state": "RT "][t["network"] ?? ""] ?? ""
            let short = ref.isEmpty ? "" : net + ref
            return (.name, kind == .motorway && !short.isEmpty ? short : name.isEmpty ? short : brief(name))
        }
    }

    static func brief(_ s: String) -> String {
        let way = ["Street": "St", "Avenue": "Ave", "Boulevard": "Blvd", "Drive": "Dr", "Road": "Rd", "Lane": "Ln", "Court": "Ct", "Parkway": "Pkwy", "Highway": "Hwy", "Place": "Pl", "Expressway": "Expy", "Circle": "Cir", "Terrace": "Ter"]
        let side = ["North": "N", "South": "S", "East": "E", "West": "W", "Northeast": "NE", "Northwest": "NW", "Southeast": "SE", "Southwest": "SW"]
        var w = s.split(separator: " ").map(String.init)
        guard w.count > 1 else { return s }
        if w.count > 2 { for i in [0, w.count - 1] { w[i] = side[w[i]] ?? w[i] } }
        if let i = w.indices.dropFirst().last(where: { way[w[$0]] != nil }), i >= w.count - 2 { w[i] = way[w[i]]! }
        return w.joined(separator: " ")
    }

    private static func lines(_ whole: Reader, closed: Bool, extent: Int32) -> [[SIMD2<Int32>]]? {
        var r = whole, all: [[SIMD2<Int32>]] = [], now: [SIMD2<Int32>] = [], x: Int32 = 0, y: Int32 = 0
        func sized(_ v: Int32) -> Int32 { extent == 4096 ? v : Int32(Int64(v) * 4096 / Int64(extent)) }
        while r.i < r.end {
            guard let c = r.number() else { return nil }
            let op = c & 7
            if op == 7 { if let a = now.first, now.last != a { now.append(a) }; continue }
            guard op == 1 || op == 2 else { return nil }
            for _ in 0 ..< c >> 3 {
                guard let a = r.number(), let b = r.number(), a < 1 << 24, b < 1 << 24 else { return nil }
                x = max(-1 << 20, min(1 << 20, x + (Int32(a >> 1) ^ -Int32(a & 1))))
                y = max(-1 << 20, min(1 << 20, y + (Int32(b >> 1) ^ -Int32(b & 1))))
                if op == 1 { if !now.isEmpty { all.append(now) }; now = [] }
                now.append([sized(x), sized(y)])
            }
        }
        if !now.isEmpty { all.append(now) }
        return all
    }
}
