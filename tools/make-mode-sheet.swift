// Renders an A4 preset validation sheet: continuous gray gradient strip,
// soft-edged radial gradient blobs, fine hatch, small text and a 100 mm ruler.
// Usage: swift tools/make-mode-sheet.swift <out.pdf>

import Foundation
import CoreGraphics
import CoreText

let pageW: CGFloat = 595
let pageH: CGFloat = 842
let left: CGFloat = 36
let contentW: CGFloat = 523

func gray(_ v: CGFloat) -> CGColor {
  CGColor(red: v, green: v, blue: v, alpha: 1)
}

func drawText(_ text: String, fontName: String, size: CGFloat, color: CGColor, x: CGFloat, baselineFromTop: CGFloat, ctx: CGContext) {
  let font = CTFontCreateWithName(fontName as CFString, size, nil)
  let attrs: [NSAttributedString.Key: Any] = [
    NSAttributedString.Key(kCTFontAttributeName as String): font,
    NSAttributedString.Key(kCTForegroundColorAttributeName as String): color,
  ]
  let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: attrs))
  ctx.textPosition = CGPoint(x: x, y: pageH - baselineFromTop)
  CTLineDraw(line, ctx)
}

let outputPath = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "mode-sheet.pdf"
var mediaBox = CGRect(x: 0, y: 0, width: pageW, height: pageH)
guard let ctx = CGContext(URL(fileURLWithPath: outputPath) as CFURL, mediaBox: &mediaBox, nil) else {
  FileHandle.standardError.write("cannot create PDF at \(outputPath)\n".data(using: .utf8)!)
  exit(1)
}
let rgb = CGColorSpaceCreateDeviceRGB()
ctx.beginPDFPage(nil)
ctx.setFillColor(gray(1))
ctx.fill(CGRect(x: 0, y: 0, width: pageW, height: pageH))

// 1. Continuous horizontal gradient strip (white -> black).
let gradTop: CGFloat = 54
let gradH: CGFloat = 64
let gradRect = CGRect(x: left, y: pageH - (gradTop + gradH), width: contentW, height: gradH)
let gradColors = [gray(1), gray(0)] as CFArray
if let grad = CGGradient(colorsSpace: rgb, colors: gradColors, locations: [0, 1]) {
  ctx.saveGState()
  ctx.clip(to: gradRect)
  ctx.drawLinearGradient(grad, start: CGPoint(x: left, y: 0), end: CGPoint(x: left + contentW, y: 0), options: [])
  ctx.restoreGState()
}

// 2. Soft radial gradient blobs.
let blobTop: CGFloat = 140
let blobCenters: [(CGFloat, CGFloat)] = [(110, 0.20), (297, 0.50), (485, 0.78)]
for (cx, dark) in blobCenters {
  let r: CGFloat = 62
  let center = CGPoint(x: cx, y: pageH - (blobTop + r))
  let colors = [gray(dark), gray(1)] as CFArray
  if let rg = CGGradient(colorsSpace: rgb, colors: colors, locations: [0, 1]) {
    ctx.drawRadialGradient(rg, startCenter: center, startRadius: 0, endCenter: center, endRadius: r, options: [])
  }
}

// 3. Fine hatch: horizontal and vertical hairlines at 0.3 pt.
let hatchTop: CGFloat = 292
let hatchH: CGFloat = 60
ctx.setLineWidth(0.3)
ctx.setStrokeColor(gray(0))
for i in stride(from: 0, through: 23, by: 1) {
  let y = pageH - (hatchTop + CGFloat(i) * 2.5)
  ctx.move(to: CGPoint(x: left, y: y))
  ctx.addLine(to: CGPoint(x: left + 240, y: y))
  ctx.strokePath()
}
for i in stride(from: 0, through: 47, by: 1) {
  let x = left + 260 + CGFloat(i) * 2.5
  ctx.move(to: CGPoint(x: x, y: pageH - hatchTop))
  ctx.addLine(to: CGPoint(x: x, y: pageH - (hatchTop + hatchH)))
  ctx.strokePath()
}

// 4. Small text.
let textTop: CGFloat = 374
drawText("The quick brown fox jumps over the lazy dog 0123456789", fontName: "Helvetica", size: 6, color: gray(0), x: left, baselineFromTop: textTop + 8, ctx: ctx)
drawText("The quick brown fox jumps over the lazy dog 0123456789", fontName: "Times New Roman", size: 6, color: gray(0), x: left, baselineFromTop: textTop + 20, ctx: ctx)
drawText("The quick brown fox jumps over the lazy dog 0123456789", fontName: "Helvetica", size: 10, color: gray(0), x: left, baselineFromTop: textTop + 38, ctx: ctx)

// 5. 100 mm ruler.
let mm = 72.0 / 25.4
let rulerTop: CGFloat = 440
let yLine = pageH - rulerTop
ctx.setLineWidth(0.5)
ctx.move(to: CGPoint(x: left, y: yLine))
ctx.addLine(to: CGPoint(x: left + 100 * mm, y: yLine))
ctx.strokePath()
for i in 0...100 {
  let tick: CGFloat = i % 10 == 0 ? 7 : (i % 5 == 0 ? 5 : 3)
  let x = left + CGFloat(i) * mm
  ctx.move(to: CGPoint(x: x, y: yLine))
  ctx.addLine(to: CGPoint(x: x, y: yLine - tick))
  ctx.strokePath()
  if i % 10 == 0 {
    drawText("\(i)", fontName: "Helvetica", size: 5, color: gray(0), x: x + 1, baselineFromTop: rulerTop - 8, ctx: ctx)
  }
}
drawText("100 mm", fontName: "Helvetica", size: 6, color: gray(0), x: left + 100 * mm + 4, baselineFromTop: rulerTop, ctx: ctx)

ctx.endPDFPage()
ctx.closePDF()
print("wrote \(outputPath)")
