import Foundation

for path in CommandLine.arguments.dropFirst() {
    let start = Date()
    guard let raw = FileManager.default.contents(atPath: path), let out = MapTile.slim(raw) else { print("bad", path); continue }
    try! out.write(to: URL(fileURLWithPath: path.replacingOccurrences(of: ".pbf", with: ".map")))
    print(path, raw.count, "->", out.count, "in", Int(Date().timeIntervalSince(start) * 1000), "ms")
}
