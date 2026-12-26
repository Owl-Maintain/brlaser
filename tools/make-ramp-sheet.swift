// Renders an A4 dot-gain calibration ramp: 21 uniform gray patches, 0%..100%
// coverage in 5% steps (3 columns x 7 rows), labelled in 6 pt Helvetica.
// Patch gray level = 1 - p/100 (0 = black ink coverage p).
// Usage: swift tools/make-ramp-sheet.swift <out.pdf>

import Foundation
import CoreGraphics
import CoreText

let pageW: CGFloat = 595
let pageH: CGFloat = 842
let cols = 3
let rows = 7
let marginX: CGFloat = 28
let marginTop: CGFloat = 34
let cellW = (pageW - 2 * marginX) / CGFloat(cols)
let cellH: CGFloat = 108
let labelH: CGFloat = 14
let patchInsetX: CGFloat = 10
let patchW = cellW - 2 * patchInsetX
let patchH: CGFloat = 82

func gray(_ v: CGFloat) -> CGColor {
  CGColor(red: v, green: v, blue: v, alpha: 1)
}

func drawText(_ text: String, size: CGFloat, color: CGColor, x: CGFloat, baselineFromTop: CGFloat, ctx: CGContext) {
  let font = CTFontCreateWithName("Helvetica" as CFString, size, nil)
  let attrs: [NSAttributedString.Key: Any] = [
    NSAttributedString.Key(kCTFontAttributeName as String): font,
    NSAttributedString.Key(kCTForegroundColorAttributeName as String): color,
  ]
  let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: attrs))
  ctx.textPosition = CGPoint(x: x, y: pageH - baselineFromTop)
  CTLineDraw(line, ctx)
}

let outputPath = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "ramp-sheet.pdf"
var mediaBox = CGRect(x: 0, y: 0, width: pageW, height: pageH)
guard let ctx = CGContext(URL(fileURLWithPath: outputPath) as CFURL, mediaBox: &mediaBox, nil) else {
  FileHandle.standardError.write("cannot create PDF at \(outputPath)\n".data(using: .utf8)!)
  exit(1)
}
ctx.beginPDFPage(nil)
ctx.setFillColor(gray(1))
ctx.fill(CGRect(x: 0, y: 0, width: pageW, height: pageH))

for i in 0..<(cols * rows) {
  let pct = i * 5  // 0, 5, ..., 100
  let col = i % cols
  let row = i / cols
  let cellX = marginX + CGFloat(col) * cellW
  let cellTop = marginTop + CGFloat(row) * cellH
  let patchX = cellX + patchInsetX
  let patchTop = cellTop + labelH
  drawText("\(pct)% coverage", size: 6, color: gray(0), x: patchX, baselineFromTop: cellTop + 10, ctx: ctx)
  let level = 1 - CGFloat(pct) / 100
  ctx.setFillColor(gray(level))
  let rect = CGRect(x: patchX, y: pageH - (patchTop + patchH), width: patchW, height: patchH)
  ctx.fill(rect)
  ctx.setFillColor(gray(0))
}

ctx.endPDFPage()
ctx.closePDF()
print("wrote \(outputPath)")
