#ifndef ASSETS_H
#define ASSETS_H
typedef struct { short x, y, w, h, ox, oy, adv; } Glyph;
typedef struct { short lineh; Glyph g[95]; } FontDef;
typedef struct { short w, h; const unsigned char *px; } Bitmap;
#define FONT_ATLAS_W 512
#define FONT_ATLAS_H 256
#define JP_LINES 42
extern const unsigned char font_atlas[131072];
extern const FontDef fonts[3];
extern const Bitmap jp_lines[JP_LINES];
#endif
