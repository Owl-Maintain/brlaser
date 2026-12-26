// Renders an A4 typography/quality test sheet to PDF (CoreGraphics + CoreText).
// Usage: swift tools/make-test-sheet.swift <out.pdf>

import Foundation
import CoreGraphics
import CoreText

let pageW: CGFloat = 595
let pageH: CGFloat = 842
let marginLeft: CGFloat = 36
let contentX: CGFloat = 148

func gray(_ v: CGFloat) -> CGColor {
  CGColor(red: v, green: v, blue: v, alpha: 1)
}

func makeLine(_ text: String, fontName: String, size: CGFloat, color: CGColor) -> CTLine {
  let font = CTFontCreateWithName(fontName as CFString, size, nil)
  let attrs: [NSAttributedString.Key: Any] = [
    NSAttributedString.Key(kCTFontAttributeName as String): font,
    NSAttributedString.Key(kCTForegroundColorAttributeName as String): color,
  ]
  return CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: attrs))
}

func lineWidth(_ line: CTLine) -> CGFloat {
  CGFloat(CTLineGetTypographicBounds(line, nil, nil, nil))
}

func drawLine(_ line: CTLine, x: CGFloat, baselineFromTop: CGFloat, ctx: CGContext) {
  ctx.textPosition = CGPoint(x: x, y: pageH - baselineFromTop)
  CTLineDraw(line, ctx)
}

func drawText(_ text: String, font: String, size: CGFloat, color: CGColor,
              x: CGFloat, baselineFromTop: CGFloat, ctx: CGContext) {
  drawLine(makeLine(text, fontName: font, size: size, color: color),
           x: x, baselineFromTop: baselineFromTop, ctx: ctx)
}

func drawLabel(_ text: String, baselineFromTop: CGFloat, ctx: CGContext) {
  drawText(text, font: "Helvetica", size: 6, color: gray(0), x: marginLeft,
           baselineFromTop: baselineFromTop, ctx: ctx)
}

let outputPath = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "test-sheet.pdf"
let outputURL = URL(fileURLWithPath: outputPath)
var mediaBox = CGRect(x: 0, y: 0, width: pageW, height: pageH)
guard let ctx = CGContext(outputURL as CFURL, mediaBox: &mediaBox, nil) else {
  FileHandle.standardError.write("cannot create PDF context at \(outputPath)\n".data(using: .utf8)!)
  exit(1)
}
ctx.beginPDFPage(nil)
ctx.setFillColor(gray(1))
ctx.fill(CGRect(x: 0, y: 0, width: pageW, height: pageH))
ctx.setFillColor(gray(0))

let pangram = "The quick brown fox jumps over the lazy dog 0123456789"
let sans = "Helvetica"
let serif = "Times New Roman"
var top: CGFloat = 36

func nextBaseline(size: CGFloat) -> CGFloat {
  let baseline = top + size
  top = baseline + size * 0.35 + 2.5
  return baseline
}

// 1. Sans and serif at several sizes.
for (family, font) in [("Sans", sans), ("Serif", serif)] {
  for size in [CGFloat(6), 7, 8, 9, 10, 12] {
    let baseline = nextBaseline(size: size)
    drawLabel("\(family) \(Int(size)) pt", baselineFromTop: baseline, ctx: ctx)
    drawText(pangram, font: font, size: size, color: gray(0),
             x: contentX, baselineFromTop: baseline, ctx: ctx)
  }
}

// 2. Bold.
for size in [CGFloat(8), 10, 12] {
  let baseline = nextBaseline(size: size)
  drawLabel("Sans Bold \(Int(size)) pt", baselineFromTop: baseline, ctx: ctx)
  drawText(pangram, font: "Helvetica-Bold", size: size, color: gray(0),
           x: contentX, baselineFromTop: baseline, ctx: ctx)
}

// 3. Reversed white-on-black.
for size in [CGFloat(8), 10] {
  let baseline = nextBaseline(size: size)
  drawLabel("Reversed \(Int(size)) pt", baselineFromTop: baseline, ctx: ctx)
  let line = makeLine(pangram, fontName: sans, size: size, color: gray(1))
  let w = lineWidth(line) + 8
  let rect = CGRect(x: contentX, y: pageH - (baseline + size * 0.25),
                    width: w, height: size * 1.25)
  ctx.setFillColor(gray(0))
  ctx.fill(rect)
  drawLine(line, x: contentX + 4, baselineFromTop: baseline, ctx: ctx)
  ctx.setFillColor(gray(0))
}

// 4. Gray text 25 / 50 / 75 percent.
for pct in [25, 50, 75] {
  let size: CGFloat = 10
  let baseline = nextBaseline(size: size)
  drawLabel("Gray \(pct)%", baselineFromTop: baseline, ctx: ctx)
  let level = 1 - CGFloat(pct) / 100
  drawText(pangram, font: sans, size: size, color: gray(level),
           x: contentX, baselineFromTop: baseline, ctx: ctx)
}

// 5. Hairlines (horizontal and vertical).
do {
  let baseline = nextBaseline(size: 10)
  drawLabel("Hairlines 0.25 / 0.5 / 1.0 pt", baselineFromTop: baseline, ctx: ctx)
  for (i, w) in [CGFloat(0.25), 0.5, 1.0].enumerated() {
    let y = pageH - (baseline + CGFloat(i) * 6)
    ctx.setLineWidth(w)
    ctx.move(to: CGPoint(x: contentX, y: y))
    ctx.addLine(to: CGPoint(x: contentX + 400, y: y))
    ctx.strokePath()
  }
  let vBase = nextBaseline(size: 10)
  drawLabel("Vertical hairlines", baselineFromTop: vBase, ctx: ctx)
  for (i, w) in [CGFloat(0.25), 0.5, 1.0].enumerated() {
    let x = contentX + CGFloat(i) * 24
    ctx.setLineWidth(w)
    ctx.move(to: CGPoint(x: x, y: pageH - vBase - 28))
    ctx.addLine(to: CGPoint(x: x, y: pageH - vBase + 4))
    ctx.strokePath()
  }
}

// 6. 1-pixel checker strip at 600 dpi (cell = 72/600 pt).
do {
  let cell: CGFloat = 72.0 / 600.0
  let cols = 300
  let rows = 25
  let baseline = nextBaseline(size: 10)
  drawLabel("1-px checker @600dpi", baselineFromTop: baseline, ctx: ctx)
  let x0 = contentX
  let yTop = pageH - (baseline - 8)
  ctx.setFillColor(gray(0))
  for r in 0..<rows {
    for c in 0..<cols where (r + c) % 2 == 0 {
      ctx.fill(CGRect(x: x0 + CGFloat(c) * cell,
                      y: yTop - CGFloat(r + 1) * cell,
                      width: cell, height: cell))
    }
  }
}

// 7. 100 mm ruler with 1 mm ticks.
do {
  let mm = 72.0 / 25.4
  let baseline = nextBaseline(size: 10) + 8
  drawLabel("Ruler 100 mm", baselineFromTop: baseline, ctx: ctx)
  let x0 = contentX
  let yLine = pageH - baseline
  ctx.setLineWidth(0.5)
  ctx.move(to: CGPoint(x: x0, y: yLine))
  ctx.addLine(to: CGPoint(x: x0 + 100 * mm, y: yLine))
  ctx.strokePath()
  for i in 0...100 {
    let tick: CGFloat = i % 10 == 0 ? 7 : (i % 5 == 0 ? 5 : 3)
    let x = x0 + CGFloat(i) * mm
    ctx.setLineWidth(0.5)
    ctx.move(to: CGPoint(x: x, y: yLine))
    ctx.addLine(to: CGPoint(x: x, y: yLine - tick))
    ctx.strokePath()
    if i % 10 == 0 {
      drawText("\(i)", font: "Helvetica", size: 5, color: gray(0),
               x: x + 1, baselineFromTop: baseline - 8, ctx: ctx)
    }
  }
  drawText("100 mm", font: "Helvetica", size: 6, color: gray(0),
           x: x0 + 100 * mm + 4, baselineFromTop: baseline, ctx: ctx)
}

ctx.endPDFPage()
ctx.closePDF()
print("wrote \(outputPath)")
