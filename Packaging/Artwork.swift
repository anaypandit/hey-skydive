import AppKit

// Keep the disk window at 620 × 340 points on both standard and Retina displays.
// Finder supplies both icons and their labels. Only the instructions are drawn here.
let target = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
func color(_ rgb: Int, _ opacity: CGFloat = 1) -> NSColor {
    NSColor(srgbRed: CGFloat((rgb >> 16) & 255) / 255,
            green: CGFloat((rgb >> 8) & 255) / 255,
            blue: CGFloat(rgb & 255) / 255, alpha: opacity)
}
func png(_ name: String, width: Int, height: Int, scale: Int, draw: (NSRect) -> Void) throws {
    let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: width * scale,
        pixelsHigh: height * scale, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true,
        isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    bitmap.size = NSSize(width: width, height: height)
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
    draw(NSRect(origin: .zero, size: bitmap.size))
    NSGraphicsContext.restoreGraphicsState()
    let data = bitmap.representation(using: .png, properties: [:])!
    try data.write(to: target.appendingPathComponent(name + ".png"))
}
func text(_ value: String, center: NSPoint, size: CGFloat, weight: NSFont.Weight, ink: NSColor) {
    let s = NSAttributedString(string: value, attributes: [
        .font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: ink])
    s.draw(at: NSPoint(x: center.x - s.size().width / 2, y: center.y - s.size().height / 2))
}
func line(_ points: [NSPoint], weight: CGFloat, ink: NSColor) {
    let path = NSBezierPath()
    path.move(to: points[0])
    for point in points.dropFirst() { path.line(to: point) }
    path.lineWidth = weight
    path.lineCapStyle = .round
    path.lineJoinStyle = .round
    ink.setStroke()
    path.stroke()
}
for scale in [1, 2] {
    try png(scale == 1 ? "Install" : "Install@2x", width: 620, height: 340, scale: scale) { rect in
        NSGradient(starting: color(0xf7fbff), ending: color(0xe0eeff))!.draw(in: rect, angle: -90)
        for (x, y, rgb) in [(20, 0, 0x95baff), (605, 30, 0x8de9f8), (320, 355, 0xffffff)] {
            let point = NSPoint(x: x, y: y)
            NSGradient(starting: color(rgb, 0.55), ending: color(rgb, 0))!.draw(
                fromCenter: point, radius: 0, toCenter: point, radius: 330, options: [])
        }
        text("Install Hey Skydive", center: NSPoint(x: 310, y: 286), size: 26,
             weight: .bold, ink: color(0x132645))
        text("Drag the app to Applications, then open it from there.",
             center: NSPoint(x: 310, y: 252), size: 15, weight: .regular, ink: color(0x415673))
        let blue = color(0x2473e5)
        line([NSPoint(x: 279, y: 151), NSPoint(x: 340, y: 151)], weight: 5, ink: blue)
        line([NSPoint(x: 324, y: 167), NSPoint(x: 340, y: 151), NSPoint(x: 324, y: 135)],
             weight: 5, ink: blue)
    }
}
// A self-contained linked button for the repository's light and dark themes.
try png("download-mac", width: 226, height: 50, scale: 3) { rect in
    let shape = NSBezierPath(roundedRect: rect, xRadius: 14, yRadius: 14)
    NSGradient(starting: color(0x1269ea), ending: color(0x0657ce))!.draw(in: shape, angle: -90)
    line([NSPoint(x: 32, y: 35), NSPoint(x: 32, y: 21)], weight: 2.1, ink: .white)
    line([NSPoint(x: 26.5, y: 26.5), NSPoint(x: 32, y: 21), NSPoint(x: 37.5, y: 26.5)],
         weight: 2.1, ink: .white)
    line([NSPoint(x: 23, y: 19), NSPoint(x: 23, y: 15.5), NSPoint(x: 41, y: 15.5),
          NSPoint(x: 41, y: 19)], weight: 2.1, ink: .white)
    text("Download for Mac", center: NSPoint(x: 128, y: 25.5), size: 17.5, weight: .semibold, ink: .white)
}
