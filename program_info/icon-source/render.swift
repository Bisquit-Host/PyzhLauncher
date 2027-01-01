import AppKit
let a = CommandLine.arguments, n = Int(a[3])!
let img = NSImage(contentsOfFile: a[1])!
let r = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: n, pixelsHigh: n, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: r)
NSGraphicsContext.current!.imageInterpolation = .high
let m = a.count > 4 ? CGFloat(n) * 100 / 1024 : 0, s = CGFloat(n) - 2 * m, box = NSRect(x: m, y: m, width: s, height: s)
if m > 0 { NSBezierPath(roundedRect: box, xRadius: s * 0.225, yRadius: s * 0.225).addClip() }
img.draw(in: box)
try! r.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: a[2]))
