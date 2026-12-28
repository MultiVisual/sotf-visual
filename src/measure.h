// Where the middle of a capital letter really is, read from painted pixels. Line boxes have uneven empty space, so they are not used for centring.
#pragma once
struct CapLine { float mid, cap; };   // pixels from the drawing point to the middle of "Н", and its height
inline CapLine MeasureCaps(Gdiplus::Font& font, float size, float scale) {   // size: pixels before scaling
    using namespace Gdiplus; int n = (int)(size * scale * 2) + 16, top = -1, bottom = 0; Bitmap b(n, n, PixelFormat32bppARGB);
    { Graphics g(&b); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); g.ScaleTransform(scale, scale); SolidBrush w(Color(255, 255, 255, 255)); g.DrawString(L"Н", 1, &font, PointF(4 / scale, 4 / scale), StringFormat::GenericTypographic(), &w); }
    BitmapData d; Rect all(0, 0, n, n); if (b.LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &d) != Ok) return { size * scale * 0.65f, size * scale * 0.7f };
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (((UINT*)((BYTE*)d.Scan0 + y * d.Stride))[x] >> 24 > 100) { if (top < 0) top = y; bottom = y + 1; break; }
    b.UnlockBits(&d); if (top < 0) return { size * scale * 0.65f, size * scale * 0.7f }; return { (top + bottom) / 2.f - 4, float(bottom - top) };
}
