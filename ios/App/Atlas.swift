import Foundation

enum Atlas {
    static let index = URL(string: "https://tiles.openfreemap.org/planet")!
    private static let most = 6_000_000
    @MainActor private static var pattern: (String, Date)?

    static func valid(_ s: String) -> [Int]? {
        let p = s.split(separator: "/", omittingEmptySubsequences: false).map { Int($0) }
        guard p.count == 3, let z = p[0], let x = p[1], let y = p[2], z == 11 || z == 14, (0 ..< 1 << z).contains(x), (0 ..< 1 << z).contains(y) else { return nil }
        return [z, x, y]
    }

    @MainActor static func square(_ s: String) async throws -> Data {
        guard let p = valid(s) else { throw Talk.Refusal.notAllowed }
        if pattern == nil || pattern!.1.timeIntervalSinceNow < -43200 {
            struct Index: Decodable { var tiles: [String] }
            let (status, d) = try await load(index)
            guard status == 200, let t = try? JSONDecoder().decode(Index.self, from: d).tiles.first, t.hasPrefix("https://tiles.openfreemap.org/") else { throw Talk.Refusal.noInternet }
            pattern = (t, .now)
        }
        var u = pattern!.0
        for (k, v) in zip(["{z}", "{x}", "{y}"], p) { u = u.replacingOccurrences(of: k, with: "\(v)") }
        guard let url = URL(string: u) else { throw Talk.Refusal.noInternet }
        let (status, raw) = try await load(url)
        if status == 204 || status == 404 { return MapTile.empty }
        guard status == 200 else { pattern = nil; throw Talk.Refusal.noInternet }
        guard let out = await Task.detached(operation: { MapTile.slim(raw) }).value else { throw Talk.Refusal.tooBig }
        return out
    }

    private static func load(_ u: URL) async throws -> (Int, Data) {
        do {
            let (d, r) = try await Web.session.data(from: u)
            guard d.count <= most else { throw Talk.Refusal.tooBig }
            return ((r as? HTTPURLResponse)?.statusCode ?? 0, d)
        } catch let e as Talk.Refusal { throw e } catch { throw Talk.Refusal.noInternet }
    }
}
