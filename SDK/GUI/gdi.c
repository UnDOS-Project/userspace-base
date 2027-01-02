#include <windows.h>
#include <undosgui/extensions.h>
#include <undoscrt/string.h>

#include "private/backend.h"
#include "private/ui_internal.h"
#include "private/win_internal.h"

#define UI_GDI_LIMIT 64
#define UI_GDI_HANDLE_TAG 0x00100000u
#define UI_GDI_STOCK_BASE 0x00007F00u
#define UI_GDI_STOCK_LAST DEFAULT_GUI_FONT

typedef enum GdiKind {
  GDI_NONE = 0,
  GDI_PEN,
  GDI_BRUSH,
  GDI_FONT,
  GDI_PALETTE /* width: palette record index; -1 for DEFAULT_PALETTE */
} GdiKind;

typedef struct GdiObject {
  GdiKind kind;
  uint8_t generation;
  COLORREF color;
  int style;
  int width;
} GdiObject;

static GdiObject objects[UI_GDI_LIMIT];

#define UI_PALETTE_LIMIT 8

typedef struct PaletteRecord {
  BOOL used;
  UINT count;
  uint32_t rgb[256]; /* 0x00RRGGBB */
} PaletteRecord;

static PaletteRecord palettes[UI_PALETTE_LIMIT];

/* CreateFontIndirect fonts, by object table index. */
typedef struct FontObject {
  LOGFONT description;
  UNDOS_FONT token;
} FontObject;

static FontObject fonts[UI_GDI_LIMIT];

void ui_gdi_reset(void) {
  memset(objects, 0, sizeof(objects));
  memset(palettes, 0, sizeof(palettes));
  memset(fonts, 0, sizeof(fonts));
}

static GdiObject stock_object(int id) {
  GdiObject object = {GDI_NONE, 0, RGB(0, 0, 0), PS_SOLID, 1};
  switch (id) {
    case WHITE_BRUSH: object.kind = GDI_BRUSH; object.color = RGB(255, 255, 255); break;
    case LTGRAY_BRUSH: object.kind = GDI_BRUSH; object.color = RGB(192, 192, 192); break;
    case GRAY_BRUSH: object.kind = GDI_BRUSH; object.color = RGB(128, 128, 128); break;
    case DKGRAY_BRUSH: object.kind = GDI_BRUSH; object.color = RGB(64, 64, 64); break;
    case BLACK_BRUSH: object.kind = GDI_BRUSH; break;
    case NULL_BRUSH: object.kind = GDI_BRUSH; object.style = PS_NULL; break;
    case WHITE_PEN: object.kind = GDI_PEN; object.color = RGB(255, 255, 255); break;
    case BLACK_PEN: object.kind = GDI_PEN; break;
    case NULL_PEN: object.kind = GDI_PEN; object.style = PS_NULL; break;
    case OEM_FIXED_FONT:
    case ANSI_FIXED_FONT:
    case ANSI_VAR_FONT:
    case SYSTEM_FONT:
    case DEVICE_DEFAULT_FONT:
    case SYSTEM_FIXED_FONT:
    case DEFAULT_GUI_FONT: object.kind = GDI_FONT; break;
    case DEFAULT_PALETTE: object.kind = GDI_PALETTE; object.width = -1; break;
    default: break;
  }
  return object;
}

/* Resolves stock objects, palette brushes and table entries. */
static BOOL resolve(uintptr_t handle, GdiObject *object) {
  if (handle >= 1 && handle <= 16) {
    GdiObject brush = {GDI_BRUSH, 0, UndosPaletteColor((UINT)handle - 1u),
                       PS_SOLID, 1};
    *object = brush;
    return TRUE;
  }
  if (handle >= UI_GDI_STOCK_BASE &&
      handle <= UI_GDI_STOCK_BASE + UI_GDI_STOCK_LAST) {
    *object = stock_object((int)(handle - UI_GDI_STOCK_BASE));
    return object->kind != GDI_NONE;
  }
  if ((handle & 0xFFF00000u) != UI_GDI_HANDLE_TAG) return FALSE;
  const uint32_t index = (uint32_t)(handle & 0xFFu);
  const uint8_t generation = (uint8_t)((handle >> 8) & 0xFFu);
  if (index >= UI_GDI_LIMIT || objects[index].kind == GDI_NONE ||
      objects[index].generation != generation)
    return FALSE;
  *object = objects[index];
  return TRUE;
}

static uintptr_t stock_handle(int id) {
  return UI_GDI_STOCK_BASE + (uintptr_t)id;
}

/* NULL for stock fonts and for anything that is not a font. */
static const FontObject *created_font(uintptr_t handle) {
  GdiObject object;
  if ((handle & 0xFFF00000u) != UI_GDI_HANDLE_TAG || !resolve(handle, &object) ||
      object.kind != GDI_FONT) return NULL;
  return &fonts[handle & 0xFFu];
}

static uintptr_t allocate(GdiKind kind, COLORREF color, int style, int width) {
  for (uint32_t i = 0; i < UI_GDI_LIMIT; ++i) {
    if (objects[i].kind != GDI_NONE) continue;
    objects[i].kind = kind;
    objects[i].generation = (uint8_t)(objects[i].generation + 1u);
    objects[i].color = color;
    objects[i].style = style;
    objects[i].width = width;
    return UI_GDI_HANDLE_TAG | ((uintptr_t)objects[i].generation << 8) | i;
  }
  ui_core_failure(UI_STATUS_OUT_OF_MEMORY, ERROR_NOT_ENOUGH_MEMORY);
  return 0;
}

static DCRecord *gdi_dc(HDC dc) {
  DCRecord *record = dc_by_handle(hdc_value(dc));
  if (!record) ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
  return record;
}

static GdiObject dc_object(const DCRecord *record, GdiKind kind) {
  GdiObject object;
  uintptr_t handle = kind == GDI_PEN ? record->pen : record->brush;
  if (handle && resolve(handle, &object) && object.kind == kind) return object;
  return stock_object(kind == GDI_PEN ? BLACK_PEN : WHITE_BRUSH);
}

/* Draws with color as the backend foreground, then restores the DC color. */
static BOOL fill_with(DCRecord *record, COLORREF color, LONG left, LONG top,
                      LONG right, LONG bottom) {
  if (right < left) { LONG t = left; left = right; right = t; }
  if (bottom < top) { LONG t = top; top = bottom; bottom = t; }
  if (left == right || top == bottom) return TRUE;
  const COLORREF saved = record->textColor;
  record->textColor = color;
  BOOL ok = backend_dc_colors(record) &&
            backend_ok(ui_backend_fill_rectangle(record->handle, left, top,
                                                  right, bottom));
  record->textColor = saved;
  return ok;
}

HGDIOBJ GetStockObject(int id) {
  if (id < 0 || id > UI_GDI_STOCK_LAST || stock_object(id).kind == GDI_NONE) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  return (HGDIOBJ)stock_handle(id);
}

HPEN CreatePen(int style, int width, COLORREF color) {
  if (style < PS_SOLID || style > PS_INSIDEFRAME || (color & 0xFF000000u)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  if (width < 1) width = 1;
  /* Dashed styles draw solid; the backend has no line patterns. */
  return (HPEN)allocate(GDI_PEN, color, style == PS_NULL ? PS_NULL : PS_SOLID,
                        width);
}

HBRUSH CreateSolidBrush(COLORREF color) {
  if (color & 0xFF000000u) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  return (HBRUSH)allocate(GDI_BRUSH, color, PS_SOLID, 1);
}

HFONT CreateFontIndirect(const LOGFONT *description) {
  if (!description) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  LOGFONT copy = *description;
  copy.lfFaceName[LF_FACESIZE - 1] = '\0';
  const BOOL bitmap = !lstrcmpi(copy.lfFaceName, "Terminal") ||
                      !lstrcmpi(copy.lfFaceName, "Fixedsys");
  const BOOL fixed = bitmap || (copy.lfPitchAndFamily & 3) == FIXED_PITCH ||
                     (copy.lfPitchAndFamily & 0xF0) == FF_MODERN;
  const UNDOS_FONT_DESCRIPTOR descriptor = {
      .source = bitmap ? UNDOS_FONT_BUILTIN_BITMAP : UNDOS_FONT_SYSTEM_DEFAULT,
      .fallback = UNDOS_GLYPH_FALLBACK_BITMAP,
      .style = copy.lfWeight >= FW_SEMIBOLD ? UNDOS_TEXT_BOLD : UNDOS_TEXT_REGULAR,
      .layout = fixed ? UNDOS_TEXT_UNIFORM_GRID : UNDOS_TEXT_PROPORTIONAL,
      .repertoire = fixed ? UNDOS_TEXT_TERMINAL : UNDOS_TEXT_BASIC,
      .generation = UNDOS_FONT_ANY_GENERATION};
  UNDOS_FONT token;
  uint32_t generation;
  if (!UndosCreateFontIndirect(&descriptor, UNDOS_FONT_NO_BASIS, &token, &generation)) return NULL;
  const uintptr_t handle = allocate(GDI_FONT, 0, 0, 0);
  if (!handle) {
    (void)ui_close_font_backend(token);
    return NULL;
  }
  fonts[handle & 0xFFu] = (FontObject){.description = copy, .token = token};
  return (HFONT)handle;
}

HFONT CreateFont(int height, int width, int escapement, int orientation, int weight,
                 DWORD italic, DWORD underline, DWORD strikeOut, DWORD charSet,
                 DWORD outPrecision, DWORD clipPrecision, DWORD quality,
                 DWORD pitchAndFamily, LPCSTR faceName) {
  LOGFONT font = {.lfHeight = height, .lfWidth = width, .lfEscapement = escapement,
                  .lfOrientation = orientation, .lfWeight = weight,
                  .lfItalic = italic != 0, .lfUnderline = underline != 0,
                  .lfStrikeOut = strikeOut != 0, .lfCharSet = (BYTE)charSet,
                  .lfOutPrecision = (BYTE)outPrecision, .lfClipPrecision = (BYTE)clipPrecision,
                  .lfQuality = (BYTE)quality, .lfPitchAndFamily = (BYTE)pitchAndFamily};
  if (faceName) (void)lstrcpyn(font.lfFaceName, faceName, LF_FACESIZE);
  return CreateFontIndirect(&font);
}

int ui_gdi_get_font(uintptr_t handle, int size, void *buffer) {
  const FontObject *font = created_font(handle);
  if (!font) return -1;
  if (!buffer) return (int)sizeof(LOGFONT);
  if (size < (int)sizeof(LOGFONT)) {
    ui_core_failure(UI_STATUS_INVALID_SIZE, ERROR_INSUFFICIENT_BUFFER);
    return 0;
  }
  memcpy(buffer, &font->description, sizeof(LOGFONT));
  return (int)sizeof(LOGFONT);
}

/* Makes the backend DC use the font. Reselecting a stock font brings back the
   DC's own font; stock fonts otherwise leave the backend font alone. */
static BOOL select_font(HDC dc, DCRecord *record, uintptr_t handle) {
  const FontObject *font = created_font(handle);
  UNDOS_FONT token;
  if (font) token = font->token;
  else if (created_font(record->font) && record->hasDefaultFont) token = record->defaultFont;
  else return TRUE;
  UNDOS_FONT previous;
  BOOL hadPrevious;
  if (!UndosSelectFont(dc, token, &previous, &hadPrevious)) return FALSE;
  /* The previous font comes back as an alias that the caller owns. */
  if (hadPrevious) (void)ui_close_private_font(previous);
  return TRUE;
}

HGDIOBJ SelectObject(HDC dc, HGDIOBJ handle) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return NULL;
  GdiObject object;
  const uintptr_t value = (uintptr_t)handle;
  if (ui_bitmap_is_handle(value)) return ui_bitmap_select(record, value);
  if (!handle || !resolve(value, &object)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return NULL;
  }
  if (object.kind == GDI_PALETTE) { /* Win32: palettes use SelectPalette */
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  uintptr_t *slot = object.kind == GDI_PEN ? &record->pen :
                    object.kind == GDI_BRUSH ? &record->brush : &record->font;
  uintptr_t previous = *slot;
  if (!previous)
    previous = stock_handle(object.kind == GDI_PEN ? BLACK_PEN :
                            object.kind == GDI_BRUSH ? WHITE_BRUSH : SYSTEM_FONT);
  if (object.kind == GDI_FONT && previous != value && !select_font(dc, record, value)) return NULL;
  *slot = value;
  return (HGDIOBJ)previous;
}

BOOL DeleteObject(HGDIOBJ handle) {
  const uintptr_t value = (uintptr_t)handle;
  GdiObject object;
  if (ui_bitmap_is_handle(value)) return ui_bitmap_delete(value);
  if (!handle || !resolve(value, &object)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return FALSE;
  }
  if ((value & 0xFFF00000u) != UI_GDI_HANDLE_TAG) return TRUE;
  for (size_t i = 0; i < UI_DC_LIMIT; ++i) {
    if (dcs[i].used && (dcs[i].pen == value || dcs[i].brush == value ||
                        dcs[i].font == value || dcs[i].palette == value)) {
      ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
      return FALSE;
    }
  }
  if (object.kind == GDI_PALETTE) palettes[object.width].used = FALSE;
  if (object.kind == GDI_FONT) (void)ui_close_private_font(fonts[value & 0xFFu].token);
  objects[value & 0xFFu].kind = GDI_NONE;
  return TRUE;
}

static PaletteRecord *palette_record(uintptr_t handle) {
  GdiObject object;
  if (!handle || !resolve(handle, &object) || object.kind != GDI_PALETTE ||
      object.width < 0) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return NULL;
  }
  return &palettes[object.width];
}

static uint32_t pack_entry(const PALETTEENTRY *entry) {
  return ((uint32_t)entry->peRed << 16) | ((uint32_t)entry->peGreen << 8) |
         entry->peBlue;
}

HPALETTE CreatePalette(const LOGPALETTE *palette) {
  if (!palette || palette->palVersion != 0x300 || !palette->palNumEntries ||
      palette->palNumEntries > 256) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  for (int i = 0; i < UI_PALETTE_LIMIT; ++i) {
    if (palettes[i].used) continue;
    const uintptr_t handle = allocate(GDI_PALETTE, 0, 0, i);
    if (!handle) return NULL;
    palettes[i].used = TRUE;
    palettes[i].count = palette->palNumEntries;
    for (UINT e = 0; e < palettes[i].count; ++e)
      palettes[i].rgb[e] = pack_entry(&palette->palPalEntry[e]);
    return (HPALETTE)handle;
  }
  ui_core_failure(UI_STATUS_OUT_OF_MEMORY, ERROR_NOT_ENOUGH_MEMORY);
  return NULL;
}

UINT SetPaletteEntries(HPALETTE palette, UINT start, UINT entries,
                       const PALETTEENTRY *colors) {
  PaletteRecord *record = palette_record((uintptr_t)palette);
  if (!record) return 0;
  if (!colors || start >= record->count) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  if (entries > record->count - start) entries = record->count - start;
  for (UINT i = 0; i < entries; ++i)
    record->rgb[start + i] = pack_entry(&colors[i]);
  return entries;
}

UINT GetPaletteEntries(HPALETTE palette, UINT start, UINT entries,
                       PALETTEENTRY *colors) {
  PaletteRecord *record = palette_record((uintptr_t)palette);
  if (!record) return 0;
  if (!colors) return record->count;
  if (start >= record->count) return 0;
  if (entries > record->count - start) entries = record->count - start;
  for (UINT i = 0; i < entries; ++i) {
    const uint32_t rgb = record->rgb[start + i];
    colors[i].peRed = (BYTE)(rgb >> 16);
    colors[i].peGreen = (BYTE)(rgb >> 8);
    colors[i].peBlue = (BYTE)rgb;
    colors[i].peFlags = 0;
  }
  return entries;
}

HPALETTE SelectPalette(HDC dc, HPALETTE palette, BOOL forceBackground) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return NULL;
  const uintptr_t value = (uintptr_t)palette;
  GdiObject object;
  if (!palette || !resolve(value, &object) || object.kind != GDI_PALETTE) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return NULL;
  }
  const uintptr_t previous =
      record->palette ? record->palette : stock_handle(DEFAULT_PALETTE);
  record->palette = object.width < 0 ? 0 : value;
  record->paletteBackground = forceBackground ? TRUE : FALSE;
  return (HPALETTE)previous;
}

UINT RealizePalette(HDC dc) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return GDI_ERROR;
  /* Memory and screen DCs have no window: the system palette is unchanged. */
  if (record->memory || !record->window) return 0;
  const uint32_t *colors = NULL;
  uint32_t count = 0; /* DEFAULT_PALETTE: only static colors */
  if (record->palette) {
    PaletteRecord *palette = palette_record(record->palette);
    if (!palette) return GDI_ERROR;
    colors = palette->rgb;
    count = palette->count;
  }
  uint32_t mapped = 0;
  const uint32_t status = ui_backend_realize_palette(
      record->window, colors, count, record->paletteBackground ? 1u : 0u,
      &mapped);
  if (!backend_ok(status)) return GDI_ERROR;
  return mapped;
}

UINT SetSystemPaletteUse(HDC dc, UINT use) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return SYSPAL_ERROR;
  if (use < SYSPAL_STATIC || use > SYSPAL_NOSTATIC256) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return SYSPAL_ERROR;
  }
  if (record->memory || !record->window) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_INVALID_HANDLE);
    return SYSPAL_ERROR;
  }
  uint32_t previous = SYSPAL_ERROR;
  if (!backend_ok(ui_backend_set_system_palette_use(record->window, use,
                                                    &previous)))
    return SYSPAL_ERROR;
  return previous;
}

UINT GetSystemPaletteUse(HDC dc) {
  if (!gdi_dc(dc)) return SYSPAL_ERROR;
  uint32_t use = SYSPAL_ERROR;
  if (!backend_ok(ui_backend_get_system_palette_use(&use))) return SYSPAL_ERROR;
  return use;
}

int GetDeviceCaps(HDC dc, int index) {
  /* Fixed logical DPI; GetDC(NULL) callers need no backend DC for it. */
  if (index == LOGPIXELSX || index == LOGPIXELSY) return 96;
  DCRecord *record = gdi_dc(dc);
  if (!record) return 0;
  UiDeviceCaps caps = {0};
  if (!backend_ok(ui_backend_get_device_caps(record->handle, &caps))) return 0;
  switch (index) {
    case HORZRES: return (int)caps.width;
    case VERTRES: return (int)caps.height;
    case BITSPIXEL: return (int)caps.bitsPerPixel;
    case PLANES: return 1;
    case NUMCOLORS:
      if (caps.paletteSize) return (int)caps.reservedColors;
      return -1;
    case RASTERCAPS:
      return RC_BITBLT | RC_STRETCHBLT | (caps.paletteSize ? RC_PALETTE : 0);
    case SIZEPALETTE: return (int)caps.paletteSize;
    case NUMRESERVED: return (int)caps.reservedColors;
    case COLORRES: return caps.paletteSize ? 18 : (int)caps.bitsPerPixel;
    default: return 0;
  }
}

BOOL MoveToEx(HDC dc, int x, int y, POINT *previous) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return FALSE;
  if (previous) {
    previous->x = record->currentX;
    previous->y = record->currentY;
  }
  record->currentX = x;
  record->currentY = y;
  return TRUE;
}

BOOL LineTo(HDC dc, int x, int y) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return FALSE;
  const GdiObject pen = dc_object(record, GDI_PEN);
  const LONG fromX = record->currentX, fromY = record->currentY;
  BOOL ok = TRUE;
  if (pen.style != PS_NULL) {
    const COLORREF saved = record->textColor;
    record->textColor = pen.color;
    ok = backend_dc_colors(record);
    const LONG dx = x > fromX ? x - fromX : fromX - x;
    const LONG dy = y > fromY ? y - fromY : fromY - y;
    for (int i = 0; ok && i < pen.width; ++i) {
      const LONG offset = i - pen.width / 2;
      const LONG ox = dx >= dy ? 0 : offset;
      const LONG oy = dx >= dy ? offset : 0;
      ok = backend_ok(ui_backend_move_to(record->handle, fromX + ox, fromY + oy)) &&
           backend_ok(ui_backend_line_to(record->handle, x + ox, y + oy));
    }
    record->textColor = saved;
  }
  if (ok) {
    record->currentX = x;
    record->currentY = y;
  }
  return ok;
}

int FillRect(HDC dc, const RECT *rect, HBRUSH brush) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return 0;
  GdiObject object;
  if (!rect) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  if (!brush || !resolve((uintptr_t)brush, &object) || object.kind != GDI_BRUSH) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return 0;
  }
  if (object.style == PS_NULL) return 1;
  return fill_with(record, object.color, rect->left, rect->top, rect->right,
                   rect->bottom) ? 1 : 0;
}

BOOL PatBlt(HDC dc, int x, int y, int width, int height, DWORD rop) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return FALSE;
  COLORREF color;
  if (rop == BLACKNESS) {
    color = RGB(0, 0, 0);
  } else if (rop == WHITENESS) {
    color = RGB(255, 255, 255);
  } else if (rop == PATCOPY) {
    const GdiObject brush = dc_object(record, GDI_BRUSH);
    if (brush.style == PS_NULL) return TRUE;
    color = brush.color;
  } else {
    /* PATINVERT/DSTINVERT need a read-back or XOR backend operation. */
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
  }
  return fill_with(record, color, x, y, x + width, y + height);
}

int SetStretchBltMode(HDC dc, int mode) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return 0;
  if (mode != COLORONCOLOR) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
  }
  const int previous = record->stretchMode;
  record->stretchMode = mode;
  return previous;
}

static BOOL copy_span(const char *text, size_t length, char *buffer) {
  if (length >= UI_FONT_TEXT_BYTES) {
    ui_core_failure(UI_STATUS_INVALID_SIZE, ERROR_INSUFFICIENT_BUFFER);
    return FALSE;
  }
  memcpy(buffer, text, length);
  buffer[length] = '\0';
  return utf8_string(buffer, UI_FONT_TEXT_BYTES, NULL, TRUE);
}

static BOOL text_length(LPCSTR text, int count, size_t *length) {
  if (!text && count != 0) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  *length = count < 0 ? strlen(text) : (size_t)count;
  return TRUE;
}

static BOOL line_height(DCRecord *record, LONG *height, UiTextMetrics *out) {
  if (!record->hasFont) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return FALSE;
  }
  UiTextMetrics metrics;
  if (!backend_ok(ui_backend_get_font_metrics(record->currentFont, &metrics)))
    return FALSE;
  *height = (LONG)metrics.lineHeight;
  if (out) *out = metrics;
  return TRUE;
}

static BOOL measure_span(DCRecord *record, const char *text, size_t length,
                         LONG *width) {
  if (!length) {
    *width = 0;
    return TRUE;
  }
  if (!record->hasFont) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return FALSE;
  }
  char buffer[UI_FONT_TEXT_BYTES];
  if (!copy_span(text, length, buffer)) return FALSE;
  UiTextExtent extent;
  if (!backend_ok(ui_backend_measure_text(record->currentFont, buffer, &extent)))
    return FALSE;
  *width = (LONG)extent.advanceWidth;
  return TRUE;
}

static BOOL draw_span(DCRecord *record, int x, int y, const char *text,
                      size_t length) {
  if (!length) return TRUE;
  char buffer[UI_FONT_TEXT_BYTES];
  if (!copy_span(text, length, buffer)) return FALSE;
  if (!backend_dc_colors(record) ||
      !backend_ok(ui_backend_draw_text(record->handle, x, y, buffer))) return FALSE;
  const FontObject *font = created_font(record->font);
  if (!font || !font->description.lfUnderline) return TRUE;
  LONG height, width;
  UiTextMetrics metrics;
  if (!line_height(record, &height, &metrics) || !measure_span(record, text, length, &width))
    return FALSE;
  LONG line = y + (LONG)metrics.baselineOffset + 1;
  if (line >= y + height) line = y + height - 1;
  return fill_with(record, record->textColor, x, line, x + width, line + 1);
}

BOOL TextOut(HDC dc, int x, int y, LPCSTR text, int count) {
  DCRecord *record = gdi_dc(dc);
  size_t length;
  if (!record || count < 0 || !text_length(text, count, &length)) {
    if (record && count < 0)
      ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  return draw_span(record, x, y, text, length);
}

BOOL ExtTextOut(HDC dc, int x, int y, UINT options, const RECT *rect,
                LPCSTR text, UINT count, const int *dx) {
  (void)dx;
  DCRecord *record = gdi_dc(dc);
  if (!record) return FALSE;
  if (options & ~(ETO_OPAQUE | ETO_CLIPPED)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_FLAGS);
    return FALSE;
  }
  if ((options & ETO_OPAQUE) && rect &&
      !fill_with(record, record->backgroundColor, rect->left, rect->top,
                 rect->right, rect->bottom))
    return FALSE;
  size_t length;
  if (!text_length(text, (int)count, &length)) return FALSE;
  /* ETO_CLIPPED is accepted; the backend clips to the paint region only. */
  return draw_span(record, x, y, text, length);
}

BOOL GetTextExtentPoint32(HDC dc, LPCSTR text, int count, SIZE *size) {
  DCRecord *record = gdi_dc(dc);
  size_t length;
  if (!record) return FALSE;
  if (!size || count < 0 || !text_length(text, count, &length)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  LONG width, height;
  if (!line_height(record, &height, NULL) ||
      !measure_span(record, text, length, &width))
    return FALSE;
  size->cx = width;
  size->cy = height;
  return TRUE;
}

BOOL GetTextExtentPoint(HDC dc, LPCSTR text, int count, SIZE *size) {
  return GetTextExtentPoint32(dc, text, count, size);
}

BOOL GetTextMetrics(HDC dc, TEXTMETRIC *metrics) {
  DCRecord *record = gdi_dc(dc);
  if (!record) return FALSE;
  if (!metrics) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  UiTextMetrics value;
  LONG height;
  if (!line_height(record, &height, &value)) return FALSE;
  memset(metrics, 0, sizeof(*metrics));
  metrics->tmAscent = (LONG)value.ascent;
  metrics->tmDescent = (LONG)value.descent;
  metrics->tmHeight = (LONG)(value.ascent + value.descent);
  metrics->tmExternalLeading = (LONG)value.lineGap;
  metrics->tmAveCharWidth = (LONG)value.cellWidth;
  metrics->tmMaxCharWidth = (LONG)value.cellWidth;
  metrics->tmWeight = FW_NORMAL;
  metrics->tmDigitizedAspectX = 96;
  metrics->tmDigitizedAspectY = 96;
  metrics->tmFirstChar = 0x20;
  metrics->tmLastChar = 0x7E;
  metrics->tmDefaultChar = '?';
  metrics->tmBreakChar = ' ';
  metrics->tmPitchAndFamily = TMPF_FIXED_PITCH;
  const FontObject *font = created_font(record->font);
  if (font) {
    const LOGFONT *description = &font->description;
    if (description->lfWeight >= FW_SEMIBOLD) metrics->tmWeight = FW_BOLD;
    metrics->tmUnderlined = description->lfUnderline;
    metrics->tmCharSet = description->lfCharSet;
    /* In Win32 TMPF_FIXED_PITCH is set for fonts that are not fixed. */
    UNDOS_FONT_DESCRIPTOR actual;
    if (UndosGetFontDescriptor(font->token, &actual) && actual.layout == UNDOS_TEXT_UNIFORM_GRID)
      metrics->tmPitchAndFamily = FF_MODERN;
  }
  return TRUE;
}

/* Removes '&' mnemonic markers; "&&" becomes a literal '&'. */
static size_t strip_prefix(const char *text, size_t length, char *out) {
  size_t used = 0;
  for (size_t i = 0; i < length; ++i) {
    if (text[i] == '&' && i + 1 < length) ++i;
    else if (text[i] == '&') continue;
    out[used++] = text[i];
  }
  return used;
}

typedef struct DrawLine {
  size_t start;
  size_t length;
  LONG width;
} DrawLine;

#define UI_DRAW_TEXT_LINES 64

static BOOL break_lines(DCRecord *record, const char *text, size_t length,
                        UINT format, LONG limit, DrawLine *lines,
                        size_t *count) {
  size_t used = 0, start = 0;
  while (start <= length && used < UI_DRAW_TEXT_LINES) {
    size_t end = start;
    if (format & DT_SINGLELINE) end = length;
    else while (end < length && text[end] != '\n') ++end;
    size_t stop = end;
    if (stop > start && text[stop - 1] == '\r') --stop;
    LONG width;
    if (!measure_span(record, text + start, stop - start, &width)) return FALSE;
    if ((format & DT_WORDBREAK) && !(format & DT_SINGLELINE) && width > limit) {
      size_t fit = start, scan = start;
      LONG fitWidth = 0;
      while (scan < stop) {
        size_t word = scan;
        while (word < stop && text[word] != ' ') ++word;
        LONG trial;
        if (!measure_span(record, text + start, word - start, &trial)) return FALSE;
        if (trial > limit && fit > start) break;
        fit = word;
        fitWidth = trial;
        scan = word;
        while (scan < stop && text[scan] == ' ') ++scan;
        if (trial > limit) break;
      }
      if (fit < stop) {
        lines[used].start = start;
        lines[used].length = fit - start;
        lines[used].width = fitWidth;
        ++used;
        start = fit;
        while (start < stop && text[start] == ' ') ++start;
        continue;
      }
    }
    lines[used].start = start;
    lines[used].length = stop - start;
    lines[used].width = width;
    ++used;
    if (end >= length) break;
    start = end + 1;
  }
  *count = used;
  return TRUE;
}

int DrawText(HDC dc, LPCSTR text, int count, RECT *rect, UINT format) {
  DCRecord *record = gdi_dc(dc);
  size_t length;
  if (!record) return 0;
  if (!rect || !text_length(text, count, &length)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  char source[UI_FONT_TEXT_BYTES];
  if (length >= sizeof(source)) {
    ui_core_failure(UI_STATUS_INVALID_SIZE, ERROR_INSUFFICIENT_BUFFER);
    return 0;
  }
  if (format & DT_NOPREFIX) {
    memcpy(source, text, length);
  } else {
    length = strip_prefix(text, length, source);
  }
  LONG lineHeight;
  if (!line_height(record, &lineHeight, NULL)) return 0;
  DrawLine lines[UI_DRAW_TEXT_LINES];
  size_t lineCount = 0;
  if (!break_lines(record, source, length, format, rect->right - rect->left,
                   lines, &lineCount))
    return 0;
  LONG widest = 0;
  for (size_t i = 0; i < lineCount; ++i)
    if (lines[i].width > widest) widest = lines[i].width;
  const LONG height = (LONG)lineCount * lineHeight;
  if (format & DT_CALCRECT) {
    rect->right = rect->left + widest;
    rect->bottom = rect->top + height;
    return (int)height;
  }
  LONG y = rect->top;
  if (format & DT_SINGLELINE) {
    if (format & DT_VCENTER) y = rect->top + (rect->bottom - rect->top - lineHeight) / 2;
    else if (format & DT_BOTTOM) y = rect->bottom - lineHeight;
  }
  for (size_t i = 0; i < lineCount; ++i, y += lineHeight) {
    LONG x = rect->left;
    if (format & DT_CENTER) x = rect->left + (rect->right - rect->left - lines[i].width) / 2;
    else if (format & DT_RIGHT) x = rect->right - lines[i].width;
    if (!draw_span(record, x, y, source + lines[i].start, lines[i].length))
      return 0;
  }
  return (int)height;
}

BOOL SetRect(RECT *rect, int left, int top, int right, int bottom) {
  if (!rect) return FALSE;
  rect->left = left;
  rect->top = top;
  rect->right = right;
  rect->bottom = bottom;
  return TRUE;
}

BOOL InflateRect(RECT *rect, int dx, int dy) {
  if (!rect) return FALSE;
  rect->left -= dx;
  rect->top -= dy;
  rect->right += dx;
  rect->bottom += dy;
  return TRUE;
}

BOOL OffsetRect(RECT *rect, int dx, int dy) {
  if (!rect) return FALSE;
  rect->left += dx;
  rect->top += dy;
  rect->right += dx;
  rect->bottom += dy;
  return TRUE;
}
