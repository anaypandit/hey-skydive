import AppKit

// Render at 620 × 492 points on both standard and Retina displays.
// Finder positions the app, Applications folder and Security shortcut over the artwork.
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
// A Finder internet location opens System Settings without launching any helper.
// It only navigates. Approval always happens in macOS, at the user's discretion.
func securityShortcut() throws {
    let url = "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Security"
    let location = target.appendingPathComponent("Security.inetloc")
    let data = try PropertyListSerialization.data(fromPropertyList: ["URL": url], format: .xml, options: 0)
    try data.write(to: location, options: .atomic)

    let workspace = NSWorkspace.shared
    let settings = "/System/Applications/System Settings.app"
    guard Bundle(path: settings)?.bundleIdentifier == "com.apple.systempreferences" else {
        throw CocoaError(.fileNoSuchFile)
    }
    // The Finder icon is 112 pt. A single 256 px render covers Retina without
    // bundling all of System Settings' large icon representations.
    let original = workspace.icon(forFile: settings)
    let icon = NSImage(size: NSSize(width: 256, height: 256))
    icon.lockFocus()
    NSGraphicsContext.current?.imageInterpolation = .high
    original.draw(in: NSRect(origin: .zero, size: icon.size))
    icon.unlockFocus()
    guard workspace.setIcon(icon, forFile: location.path) else {
        throw CocoaError(.fileWriteUnknown)
    }
}
try securityShortcut()

// Leave room on the right for the actual clickable shortcut and its Finder label.
func firstLaunch() {
    let box = NSBezierPath(roundedRect: NSRect(x: 26, y: 42, width: 568, height: 162),
                           xRadius: 18, yRadius: 18)
    color(0xffffff, 0.82).setFill()
    box.fill()
    let ink = color(0x172d4f)
    let blue = color(0x1255b1)
    func row(_ parts: [(String, NSFont.Weight)], at y: CGFloat, size: CGFloat,
             x: CGFloat = 48, tint: NSColor) {
        let line = NSMutableAttributedString()
        for (part, weight) in parts {
            line.append(NSAttributedString(string: part, attributes: [
                .font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: tint]))
        }
        precondition(x + line.size().width <= 416, "First-launch instructions overlap the shortcut")
        line.draw(at: NSPoint(x: x, y: y - line.size().height/2))
    }
    row([("If macOS can’t verify Hey Skydive", .bold)], at: 179, size: 17, tint: ink)
    row([("Continue only if you trust this download.", .regular)],
        at: 157, size: 14, tint: color(0x455874))
    let steps: [[(String, NSFont.Weight)]] = [
        [("Click ", .regular), ("Done", .semibold), (" in the warning.", .regular)],
        [("Double-click ", .regular), ("Security", .semibold), (". Click ", .regular),
         ("Open", .semibold), (" if prompted.", .regular)],
        [("Click ", .regular), ("Open Anyway", .semibold), (" for Hey Skydive and confirm.", .regular)]
    ]
    line([NSPoint(x: 424, y: 62), NSPoint(x: 424, y: 184)], weight: 1, ink: color(0xd6e3f4))
    for (index, step) in steps.enumerated() {
        let y = CGFloat(127 - 29 * index)
        color(0xe2eeff).setFill()
        NSBezierPath(ovalIn: NSRect(x: 48, y: y-10, width: 20, height: 20)).fill()
        text(String(index+1), center: NSPoint(x: 58, y: y), size: 12,
             weight: .bold, ink: blue)
        row(step, at: y, size: 14.5, x: 77, tint: ink)
    }
}
for scale in [1, 2] {
    try png(scale == 1 ? "Install" : "Install@2x", width: 620, height: 492, scale: scale) { rect in
        NSGradient(starting: color(0xf7fbff), ending: color(0xe0eeff))!.draw(in: rect, angle: -90)
        NSGraphicsContext.current?.cgContext.translateBy(x: 0, y: 22)
        for (x, y, rgb) in [(20, 95, 0x95baff), (605, 120, 0x8de9f8), (320, 485, 0xffffff)] {
            let point = NSPoint(x: x, y: y)
            NSGradient(starting: color(rgb, 0.55), ending: color(rgb, 0))!.draw(
                fromCenter: point, radius: 0, toCenter: point, radius: 330, options: [])
        }
        text("Install Hey Skydive", center: NSPoint(x: 310, y: 428), size: 26,
             weight: .bold, ink: color(0x132645))
        text("Drag the app to Applications, then open it from there.",
             center: NSPoint(x: 310, y: 395), size: 15, weight: .regular, ink: color(0x415673))
        let blue = color(0x2473e5)
        line([NSPoint(x: 279, y: 302), NSPoint(x: 340, y: 302)], weight: 5, ink: blue)
        line([NSPoint(x: 324, y: 318), NSPoint(x: 340, y: 302), NSPoint(x: 324, y: 286)],
             weight: 5, ink: blue)
        firstLaunch()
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
// A small example of the relevant System Settings row, with no account or desktop details.
try png("open-anyway", width: 540, height: 108, scale: 2) { rect in
    func fill(_ frame: NSRect, _ radius: CGFloat, _ shade: Int) {
        color(shade).setFill()
        NSBezierPath(roundedRect: frame, xRadius: radius, yRadius: radius).fill()
    }
    let ink = color(0x1f2329)
    fill(rect, 16, 0xf1f2f5)
    fill(NSRect(x: 14, y: 14, width: 512, height: 50), 11, 0xffffff)
    let button = NSRect(x: 397, y: 26, width: 115, height: 26)
    fill(button, 7, 0xeceef2)
    let outline = NSBezierPath(roundedRect: button.insetBy(dx: -3, dy: -3), xRadius: 10, yRadius: 10)
    outline.lineWidth = 2
    color(0x1269ea).setStroke()
    outline.stroke()
    text("Open Anyway", center: NSPoint(x: button.midX, y: button.midY), size: 14, weight: .medium, ink: ink)
    for (label, y, weight) in [("Security", 83, NSFont.Weight.semibold),
                               ("“Hey Skydive” was blocked to protect your Mac.", 39, .regular)] {
        let item = NSAttributedString(string: label, attributes: [
            .font: NSFont.systemFont(ofSize: 14, weight: weight), .foregroundColor: ink])
        item.draw(at: NSPoint(x: 26, y: CGFloat(y) - item.size().height/2))
    }
}
