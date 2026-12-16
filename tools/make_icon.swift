// Renders the SFM Player app icon (Resources/icon.png, 1024x1024).
// Usage: swift tools/make_icon.swift Resources/icon.png
import AppKit
import CoreGraphics

let size = 1024
let out = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "icon.png"

func rgb(_ hex: UInt32, _ alpha: CGFloat = 1) -> CGColor {
    CGColor(srgbRed: CGFloat((hex >> 16) & 0xff) / 255, green: CGFloat((hex >> 8) & 0xff) / 255,
            blue: CGFloat(hex & 0xff) / 255, alpha: alpha)
}

let space = CGColorSpace(name: CGColorSpace.sRGB)!
let ctx = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0,
                    space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!

// macOS icon grid: 824 px rounded square centred on the 1024 canvas
let body = CGRect(x: 100, y: 100, width: 824, height: 824)
let corner: CGFloat = 185

// soft drop shadow + body
ctx.saveGState()
ctx.setShadow(offset: CGSize(width: 0, height: -12), blur: 28, color: rgb(0x000000, 0.45))
ctx.addPath(CGPath(roundedRect: body, cornerWidth: corner, cornerHeight: corner, transform: nil))
ctx.setFillColor(rgb(0x1c1e22))
ctx.fillPath()
ctx.restoreGState()

ctx.saveGState()
ctx.addPath(CGPath(roundedRect: body, cornerWidth: corner, cornerHeight: corner, transform: nil))
ctx.clip()
let bg = CGGradient(colorsSpace: space, colors: [rgb(0x2b2e35), rgb(0x141518)] as CFArray, locations: [0, 1])!
ctx.drawLinearGradient(bg, start: CGPoint(x: 0, y: body.maxY), end: CGPoint(x: 0, y: body.minY), options: [])

// 4x4 pads in the app's instrument colours; pad 1 (bottom-left) is being hit
let colours: [UInt32] = [
    0xff6a48, 0xff6a48, 0xffb340, 0xf5d44a,   // kicks, snare, clap
    0x5fd38d, 0x45c8e6, 0x5fd38d, 0x45c8e6,   // toms, hats
    0x6b95ff, 0xc3e05c, 0xb784ff, 0xb784ff,   // cymbal, rim, perc
    0xb784ff, 0xff63a8, 0x6b95ff, 0xb784ff,
]
let margin: CGFloat = 150, gap: CGFloat = 34
let cell = (body.width - 2 * margin + 100 - 3 * gap) / 4
let origin = CGPoint(x: body.minX + margin - 50, y: body.minY + margin - 50)
for i in 0..<16 {
    let col = i % 4, row = i / 4   // row 0 at the bottom
    let r = CGRect(x: origin.x + CGFloat(col) * (cell + gap), y: origin.y + CGFloat(row) * (cell + gap),
                   width: cell, height: cell)
    let path = CGPath(roundedRect: r, cornerWidth: 34, cornerHeight: 34, transform: nil)
    let lit = i == 0 || i == 6 || i == 9
    if lit {
        ctx.saveGState()
        ctx.setShadow(offset: .zero, blur: 60, color: rgb(colours[i], 0.8))
        ctx.addPath(path)
        ctx.setFillColor(rgb(colours[i]))
        ctx.fillPath()
        ctx.restoreGState()
    } else {
        ctx.addPath(path)
        ctx.setFillColor(rgb(colours[i], 0.22))
        ctx.fillPath()
        // colour strip along the bottom of each pad, like in the app
        let strip = CGRect(x: r.minX + 26, y: r.minY + 18, width: r.width - 52, height: 12)
        ctx.addPath(CGPath(roundedRect: strip, cornerWidth: 6, cornerHeight: 6, transform: nil))
        ctx.setFillColor(rgb(colours[i], 0.85))
        ctx.fillPath()
    }
}
ctx.restoreGState()

// subtle top highlight on the body edge
ctx.addPath(CGPath(roundedRect: body.insetBy(dx: 2, dy: 2), cornerWidth: corner - 2, cornerHeight: corner - 2, transform: nil))
ctx.setStrokeColor(rgb(0xffffff, 0.07))
ctx.setLineWidth(4)
ctx.strokePath()

let image = ctx.makeImage()!
let rep = NSBitmapImageRep(cgImage: image)
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: out))
print("wrote \(out)")
