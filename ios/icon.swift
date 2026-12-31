import AppKit
let n = 1024
let c = CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
func ink(_ h: Int, _ a: CGFloat = 1) -> CGColor { CGColor(srgbRed: CGFloat(h >> 16) / 255, green: CGFloat(h >> 8 & 255) / 255, blue: CGFloat(h & 255) / 255, alpha: a) }
c.setFillColor(ink(0x050908)); c.fill(CGRect(x: 0, y: 0, width: n, height: n))
let r: CGFloat = 118
func hex(_ x: CGFloat, _ y: CGFloat, _ s: CGFloat) -> CGPath {
    let p = CGMutablePath()
    for i in 0..<6 { let a = CGFloat(i) * .pi / 3 + .pi / 6, q = CGPoint(x: x + s * cos(a), y: y + s * sin(a)); if i == 0 { p.move(to: q) } else { p.addLine(to: q) } }
    p.closeSubpath()
    return p
}
for q in -2...2 { for t in -2...2 where abs(q + t) <= 2 {
    let x = 512 + r * 1.732 * (CGFloat(q) + CGFloat(t) / 2), y = 512 + r * 1.5 * CGFloat(t), d = max(abs(q), abs(t), abs(q + t))
    c.addPath(hex(x, y, r * 0.86))
    if d == 0 { c.setFillColor(ink(0xCC8E35)); c.fillPath() }
    else { c.setStrokeColor(ink(d == 1 ? 0x6FB98C : 0x2F6B57)); c.setLineWidth(d == 1 ? 20 : 14); c.strokePath() }
} }
let rep = NSBitmapImageRep(cgImage: c.makeImage()!)
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
