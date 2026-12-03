#pragma once
// Вся графика нарисована кодом: готический шрифт, рука, фигура.
namespace art
{
using namespace juce;

// Буквы: ширина | штрихи через ';' | точки "x,y" в сетке высотой 10
struct Glyph { juce_wchar c; float w; const char* s; };
static const Glyph glyphs[] = {
 { 0x410, 6, "0,10 0,3 3,0 6,3 6,10;0,6 6,6" },                       // А
 { 0x411, 6, "6,0 0,0 0,10 4,10 6,8 6,6 4,4.5 0,4.5" },               // Б
 { 0x412, 6, "0,0 0,10 4,10 6,8 6,6.5 4,5 0,5;0,0 3.5,0 5,1.5 5,3.5 3.5,5" }, // В
 { 0x413, 5, "0,10 0,0 4,0 5,1.8" },                                  // Г
 { 0x414, 7, "0,12 0,9 7,9 7,12;1,9 2,6 2,2 4,0 6,0 6,9" },           // Д
 { 0x415, 5, "5,0 2,0 0,2 0,8 2,10 5,10;0,5 4,5" },                   // Е
 { 0x401, 5, "5,0 2,0 0,2 0,8 2,10 5,10;0,5 4,5;1,-2.6 1.6,-2;3.8,-2.6 4.4,-2" }, // Ё
 { 0x417, 5, "0,1.5 2,0 4,0 5,1.5 5,3.5 3,5 5,6.5 5,8.5 3,10 2,10 0,8.5" }, // З
 { 0x418, 6, "0,0 0,8.5 1.5,10 6,3;6,0 6,10" },                       // И
 { 0x41A, 6, "0,0 0,10;6,0 4.5,0 0,5.5;2,4 6,8 6,10" },               // К
 { 0x41B, 6, "0,10 1.5,9 2,2 4,0 6,0 6,10" },                         // Л
 { 0x41C, 8, "0,10 0,2 2,0 4,2 4,7;4,2 6,0 8,2 8,10" },               // М
 { 0x41D, 6, "0,0 0,10;6,0 6,10;0,5.5 6,4.5" },                       // Н
 { 0x41E, 6, "2,0 4,0 6,2 6,8 4,10 2,10 0,8 0,2 2,0" },               // О
 { 0x41F, 6, "0,10 0,0 4.5,0 6,1.5 6,10" },                           // П
 { 0x420, 6, "0,0 0,12.5;0,1.5 2,0 4,0 6,2 6,4 4,6 0,6" },            // Р
 { 0x421, 5, "5,1.8 3.8,0 2,0 0,2 0,8 2,10 3.8,10 5,8.2" },           // С
 { 0x422, 6, "0,1.5 1,0 6,0;3,0 3,8.5 4.5,10" },                      // Т
 { 0x427, 6, "0,0 0,4 1.5,5.5 6,4.5;6,0 6,10" },                      // Ч
 { 0x428, 8, "0,0 0,9 1,10 8,10 8,0;4,0 4,10" },                      // Ш
 { 0x429, 8, "0,0 0,9 1,10 8,10 8,0;4,0 4,10;8,10 9,10 9,12.5" },     // Щ
 { 0x42C, 5, "0,0 0,10 3.5,10 5,8.5 5,6.5 3.5,5 0,5" },               // Ь
 { '0',   5, "1.5,0 3.5,0 5,2 5,8 3.5,10 1.5,10 0,8 0,2 1.5,0;0.5,8.5 4.5,1.5" }
};

static const Glyph* find (juce_wchar c)
{
    for (auto& g : glyphs) if (g.c == c) return &g;
    return nullptr;
}

// Готическое письмо широким пером под углом
inline void gothic (Graphics& g, const String& text, float cx, float top, float height, Colour col, Colour shadow)
{
    const float u = height / 10.f, gap = 3.1f;
    float total = -gap;
    for (int i = 0; i < text.length(); ++i)
        total += (find (text[i]) ? find (text[i])->w : 2.f) + gap;
    float x = cx - total * u / 2;
    Path p;
    const Point<float> nib (u * 0.95f, -u * 0.95f);
    auto quad = [&p] (Point<float> a, Point<float> b, Point<float> n)
    {
        auto q0 = a - n, q1 = a + n, q2 = b + n, q3 = b - n;
        const float area = (q1.x - q0.x) * (q2.y - q0.y) - (q1.y - q0.y) * (q2.x - q0.x)
                         + (q2.x - q0.x) * (q3.y - q0.y) - (q2.y - q0.y) * (q3.x - q0.x);
        if (area < 0) std::swap (q1, q3);
        p.startNewSubPath (q0); p.lineTo (q1); p.lineTo (q2); p.lineTo (q3); p.closeSubPath();
    };
    for (int i = 0; i < text.length(); ++i)
    {
        auto* gl = find (text[i]);
        if (gl == nullptr) { x += (2.f + gap) * u; continue; }
        for (auto& stroke : StringArray::fromTokens (String (gl->s), ";", ""))
        {
            Array<Point<float>> pts;
            for (auto& t : StringArray::fromTokens (stroke, " ", ""))
                pts.add ({ x + t.upToFirstOccurrenceOf (",", false, false).getFloatValue() * u,
                           top + t.fromFirstOccurrenceOf (",", false, false).getFloatValue() * u });
            for (int k = 0; k + 1 < pts.size(); ++k)
            {
                auto a = pts[k], b = pts[k + 1];
                quad (a, b, nib * 0.72f);
                quad (a, b, { u * 0.18f, u * 0.18f });
                if (std::abs (a.x - b.x) < 0.1f && std::abs (a.y - b.y) > 3 * u)
                    for (auto e : { a, b })
                        quad (e - Point<float> (u * 0.55f, u * 0.55f), e + Point<float> (u * 0.55f, u * 0.55f), nib * 0.8f);
            }
            // острые хвосты на концах штрихов
            auto first = pts.getFirst(), last = pts.getLast();
            if (first != last)
            {
                p.addTriangle (first + nib * 0.7f, first - nib * 0.1f, first + Point<float> (u * 1.5f, -u * 1.7f));
                p.addTriangle (last - nib * 0.7f, last + nib * 0.1f, last + Point<float> (-u * 1.3f, u * 1.8f));
            }
        }
        x += (gl->w + gap) * u;
    }
    p.setUsingNonZeroWinding (true);
    g.setColour (shadow);
    g.fillPath (p, AffineTransform::translation (u * 0.7f, u * 0.8f));
    g.setColour (Colours::black);
    g.strokePath (p, PathStrokeType (2.2f));
    g.setColour (col);
    g.fillPath (p);
}

// Сужающийся сегмент пальца
inline Path limb (Point<float> a, Point<float> b, float ra, float rb)
{
    Path p;
    const auto d = (b - a) / jmax (0.001f, a.getDistanceFrom (b));
    const Point<float> n (-d.y, d.x);
    p.startNewSubPath (a - n * ra); p.lineTo (b - n * rb);
    p.lineTo (b + n * rb); p.lineTo (a + n * ra); p.closeSubPath();
    p.addEllipse (a.x - ra, a.y - ra, ra * 2, ra * 2);
    p.addEllipse (b.x - rb, b.y - rb, rb * 2, rb * 2);
    p.setUsingNonZeroWinding (true);
    return p;
}

// Костлявая рука, лезущая из могилы. Холст 260 x 600.
inline void hand (Graphics& g, AffineTransform t)
{
    struct Seg { Point<float> a, b; float ra, rb; };
    struct Finger { Point<float> j[4]; float r; Point<float> tip; };
    const Seg base[] = {
        { { 175, 640 }, { 140, 440 }, 44, 25 },
        { { 140, 440 }, { 130, 370 }, 27, 34 },
        { { 122, 410 }, { 98, 340 }, 17, 19 },
        { { 140, 410 }, { 168, 335 }, 17, 18 }
    };
    const Finger fingers[] = {
        { { { 118, 410 }, { 72, 372 }, { 45, 330 }, { 34, 290 } }, 17, { 38, 232 } },
        { { { 102, 345 }, { 76, 272 }, { 67, 213 }, { 71, 166 } }, 14, { 94, 104 } },
        { { { 127, 338 }, { 122, 250 }, { 126, 180 }, { 138, 126 } }, 14, { 166, 66 } },
        { { { 152, 338 }, { 168, 262 }, { 180, 203 }, { 191, 158 } }, 13, { 216, 100 } },
        { { { 170, 352 }, { 200, 300 }, { 217, 257 }, { 227, 222 } }, 11, { 247, 172 } }
    };
    Path skin;
    for (auto& s : base) skin.addPath (limb (s.a, s.b, s.ra, s.rb));
    Path palm;
    palm.startNewSubPath (120, 440); palm.lineTo (88, 345); palm.lineTo (127, 322);
    palm.lineTo (180, 345); palm.lineTo (160, 440); palm.closeSubPath();
    skin.addPath (palm);
    for (auto& f : fingers)
        for (int i = 0; i < 3; ++i)
        {
            const float r0 = f.r * (1.f - i * 0.2f), r1 = f.r * (1.f - (i + 1) * 0.2f);
            const auto mid = (f.j[i] + f.j[i + 1]) / 2.f;
            skin.addPath (limb (f.j[i], mid, r0, r1 * 0.82f));
            skin.addPath (limb (mid, f.j[i + 1], r1 * 0.82f, r1 + 1.2f));
        }
    skin.setUsingNonZeroWinding (true);

    g.setColour (Colour (0x50b0000c));
    g.strokePath (skin, PathStrokeType (16.f), t);
    g.setColour (Colour (0xff050404));
    g.strokePath (skin, PathStrokeType (5.f), t);
    g.setGradientFill (ColourGradient (Colour (0xffcbc2b6), Point<float> (80, 150).transformedBy (t),
                                       Colour (0xff3a3232), Point<float> (190, 560).transformedBy (t), false));
    g.fillPath (skin, t);

    // сухожилия, суставы, вены
    for (auto& f : fingers)
    {
        Path tendon;
        tendon.startNewSubPath (142, 435); tendon.quadraticTo (f.j[0].x + 6, f.j[0].y + 34, f.j[0].x, f.j[0].y);
        g.setColour (Colour (0x552a1f20)); g.strokePath (tendon, PathStrokeType (3.f), t);
        for (int i = 1; i < 3; ++i)
        {
            const auto d = (f.j[i + 1] - f.j[i - 1]) / f.j[i + 1].getDistanceFrom (f.j[i - 1]);
            const Point<float> n (-d.y, d.x);
            const float r = f.r * (1.f - i * 0.2f) * 0.75f;
            for (float o : { -2.5f, 2.5f })
            {
                Path c;
                c.startNewSubPath (f.j[i] + n * r + d * o);
                c.quadraticTo (f.j[i] + d * (o + 3.f), f.j[i] - n * r + d * o);
                g.setColour (Colour (0x99201718)); g.strokePath (c, PathStrokeType (1.2f), t);
            }
        }
    }
    // чёрные ногти
    for (auto& f : fingers)
    {
        const auto root = f.j[3] + (f.j[2] - f.j[3]) * 0.38f;
        const auto d = (f.j[3] - root) / f.j[3].getDistanceFrom (root);
        const Point<float> n (-d.y, d.x);
        const float w = f.r * 0.5f;
        Path nail;
        nail.startNewSubPath (root);
        nail.cubicTo (f.j[3] + n * w * 1.5f, f.j[3] + d * 22.f + n * w, f.tip);
        nail.cubicTo (f.j[3] + d * 24.f - n * w * 0.3f, f.j[3] - n * w * 1.5f, root);
        nail.closeSubPath();
        g.setColour (Colour (0xffd9d0c4)); g.strokePath (nail, PathStrokeType (1.6f), t);
        g.setColour (Colour (0xff020202)); g.fillPath (nail, t);
        Path shine;
        shine.startNewSubPath (root + n * w * 0.4f + d * 5.f);
        shine.quadraticTo (f.j[3] + n * w * 0.55f, f.j[3] + d * 25.f + n * 2.f);
        g.setColour (Colours::white.withAlpha (0.75f));
        g.strokePath (shine, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded), t);
    }
    // кровь по руке
    const Point<float> drips[] = { { 100, 350 }, { 132, 372 }, { 160, 346 }, { 128, 425 }, { 150, 470 } };
    float len = 55;
    for (auto q : drips)
    {
        g.setColour (Colour (0xe0780309));
        g.strokePath (limb (q, q.translated (4, len), 1.2f, 2.8f), PathStrokeType (0.5f), t);
        g.fillPath (limb (q, q.translated (4, len), 1.2f, 3.2f), t);
        g.fillPath (limb (q.translated (-9, -3), q.translated (7, 2), 4.f, 2.f), t);
        len = 30 + std::fmod (len * 2.3f, 70.f);
    }
}

// Стилизованный силуэт в духе Рика Овенса. Холст 260 x 600.
inline void rick (Graphics& g, AffineTransform t)
{
    auto shape = [&] (const char* svg, Colour c)
    {
        auto p = Drawable::parseSVGPath (svg);
        g.setColour (c); g.fillPath (p, t);
        return p;
    };
    auto line = [&] (const char* svg, Colour c, float w)
    {
        g.setColour (c);
        g.strokePath (Drawable::parseSVGPath (svg),
                      PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded), t);
    };
    g.setGradientFill (ColourGradient (Colour (0x66900a12), Point<float> (130, 230).transformedBy (t),
                                       Colour (0x00000000), Point<float> (130, 480).transformedBy (t), true));
    g.fillPath (Drawable::parseSVGPath ("M -10 20 L 270 20 L 270 520 L -10 520 Z"), t);

    // волосы сзади
    auto back = shape ("M130 92 C78 94 66 150 64 215 C60 300 48 370 34 430 L104 400 L158 400 L226 430 C212 370 200 300 196 215 C194 150 182 94 130 92 Z", Colour (0xff070606));
    g.setColour (Colour (0x66a01018)); g.strokePath (back, PathStrokeType (1.5f), t);
    // плащ с острыми плечами
    auto coat = shape ("M130 330 L92 318 L10 288 L30 360 L2 600 L258 600 L230 360 L250 288 L168 318 Z", Colour (0xff0b0a0a));
    g.setColour (Colour (0xff6a1015)); g.strokePath (coat, PathStrokeType (1.5f), t);
    line ("M92 318 L124 430 L104 600", Colour (0xff2c2827), 2.f);
    line ("M168 318 L136 430 L172 600", Colour (0xff2c2827), 2.f);
    line ("M30 360 L70 470 L52 600", Colour (0xff211e1d), 2.f);
    line ("M230 360 L188 480 L214 600", Colour (0xff211e1d), 2.f);
    // шея и лицо
    shape ("M112 262 L110 322 L130 366 L150 322 L148 262 Z", Colour (0xff6f625b));
    g.setGradientFill (ColourGradient (Colour (0xffc9bcae), Point<float> (118, 150).transformedBy (t),
                                       Colour (0xff4d413d), Point<float> (180, 290).transformedBy (t), false));
    g.fillPath (Drawable::parseSVGPath ("M130 112 C102 112 90 140 90 178 C90 206 93 224 99 246 C104 268 116 290 130 292 C144 290 156 268 161 246 C167 224 170 206 170 178 C170 140 158 112 130 112 Z"), t);
    // впалые щёки и глазницы
    shape ("M93 205 C104 218 112 235 112 258 C102 248 96 232 93 205 Z", Colour (0x884a3a36));
    shape ("M167 205 C156 218 148 235 148 258 C158 248 164 232 167 205 Z", Colour (0xaa3a2c2a));
    shape ("M96 180 C104 171 118 172 124 181 C118 194 102 194 96 180 Z", Colour (0xcc241a1a));
    shape ("M136 181 C142 172 156 171 164 180 C158 194 142 194 136 181 Z", Colour (0xcc241a1a));
    line ("M95 174 L123 177", Colour (0xff2a201e), 2.6f);
    line ("M137 177 L165 174", Colour (0xff2a201e), 2.6f);
    line ("M102 183 L119 184", Colour (0xff050303), 3.f);
    line ("M141 184 L158 183", Colour (0xff050303), 3.f);
    line ("M128 182 L124 222 L131 227 L137 222", Colour (0xaa3d2f2b), 1.8f);
    line ("M113 250 C121 246 126 248 130 249 C134 248 139 246 147 250", Colour (0xff35201f), 2.2f);
    line ("M119 257 L141 257", Colour (0x883d2b29), 1.5f);
    line ("M121 276 L139 276", Colour (0x554a3a36), 1.2f);
    // прямые длинные пряди с пробором
    shape ("M131 100 C96 100 80 130 80 180 C80 250 78 320 60 398 L96 372 C102 300 88 240 92 188 C95 148 112 128 131 108 Z", Colour (0xff050404));
    shape ("M129 100 C164 100 180 130 180 180 C180 250 182 320 200 398 L164 372 C158 300 172 240 168 188 C165 148 148 128 129 108 Z", Colour (0xff050404));
    line ("M128 108 C100 122 86 160 86 220 C86 280 82 330 70 372", Colour (0x777d7470), 1.f);
    line ("M122 106 C96 118 84 150 82 196", Colour (0x557d7470), 1.f);
    line ("M132 108 C160 122 174 160 174 220 C174 280 178 330 190 372", Colour (0x777d7470), 1.f);
    line ("M138 106 C164 118 176 150 178 196", Colour (0x557d7470), 1.f);
}
}
