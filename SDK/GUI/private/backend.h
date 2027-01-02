#ifndef UNDOSGUI_PRIVATE_BACKEND_H
#define UNDOSGUI_PRIVATE_BACKEND_H

#include <stdint.h>

#define UI_FONT_NONE UINT32_MAX

enum UiStatus {
  UI_STATUS_OK = 0,
  UI_STATUS_UNKNOWN = 0xFFFFFFFFu,
  UI_STATUS_INVALID_SIZE = 0xFFFFFFFEu,
  UI_STATUS_OUT_OF_MEMORY = 0xFFFFFFFDu,
  UI_STATUS_INVALID_ADDRESS = 0xFFFFFFFCu,
  UI_STATUS_INVALID_ARGUMENT = 0xFFFFFFFBu,
  UI_STATUS_UNSUPPORTED = 0xFFFFFFFAu,
  UI_STATUS_TIMEOUT = 0xFFFFFFF9u,
  UI_STATUS_RETRY = 0xFFFFFFF8u,
  UI_STATUS_NOT_FOUND = 0xFFFFFFF7u,
  UI_STATUS_ALREADY_EXISTS = 0xFFFFFFF6u,
  UI_STATUS_ACCESS_DENIED = 0xFFFFFFF5u,
  UI_STATUS_RESOURCE_CONFLICT = 0xFFFFFFF4u,
  UI_STATUS_ABANDONED = 0xFFFFFFF3u
};

enum UiWindowStyle {
  UI_WINDOW_VISIBLE = 1u,
  UI_WINDOW_CAPTION = 2u,
  UI_WINDOW_BORDER = 4u,
  UI_WINDOW_CHILD = 8u
};

enum UiWindowLongIndex {
  UI_WINDOW_PROC = 0,
  UI_WINDOW_USERDATA = 1,
  UI_WINDOW_STYLE = 2,
  UI_WINDOW_PARENT = 3
};

enum UiShowCommand {
  UI_SHOW_HIDE = 0,
  UI_SHOW_SHOW = 1,
  UI_SHOW_MINIMIZE = 2,
  UI_SHOW_MAXIMIZE = 3,
  UI_SHOW_RESTORE = 4
};

enum UiMenuFlags {
  UI_MENU_STRING = 0,
  UI_MENU_GRAYED = 1,
  UI_MENU_DISABLED = 2,
  UI_MENU_CHECKED = 8,
  UI_MENU_POPUP = 16,
  UI_MENU_SEPARATOR = 2048
};

typedef struct UiRect {
  int32_t left, top, right, bottom;
} UiRect;

typedef struct UiMessage {
  uint32_t hwnd, message, wParam, lParam, time;
  // Kernel modifier mask (UNDOS_KEYSTATE_* bits); key messages only.
  uint32_t modifiers;
} UiMessage;

typedef struct UiPaintInfo {
  UiRect rcPaint;
  uint32_t erased;
} UiPaintInfo;

typedef struct UiTextMetrics {
  uint32_t generation, ascent, descent, lineGap, lineHeight, baselineOffset;
  uint32_t cellWidth, cellHeight;
  int32_t inkLeft, inkTop, inkRight, inkBottom;
} UiTextMetrics;

typedef struct UiFontDescriptor {
  uint32_t source, fallback, style, layout, repertoire, generation;
} UiFontDescriptor;

typedef struct UiTextExtent {
  uint32_t generation, advanceWidth, lineHeight, baselineOffset;
  int32_t inkLeft, inkTop, inkRight, inkBottom;
} UiTextExtent;

#ifdef __cplusplus
extern "C" {
#endif

uint32_t ui_backend_register_class(const char *name, uintptr_t procedure,
                                  uint32_t background, uint32_t *atom);
uint32_t ui_backend_create_window(const char *className, const char *title,
                                  uint32_t style, int32_t x, int32_t y,
                                  int32_t width, int32_t height,
                                  uint32_t parent, uint32_t userData,
                                  uint32_t *window);
uint32_t ui_backend_destroy_window(uint32_t window);
uint32_t ui_backend_show_window(uint32_t window, uint32_t command);
uint32_t ui_backend_move_window(uint32_t window, int32_t x, int32_t y,
                                int32_t width, int32_t height);
uint32_t ui_backend_invalidate(uint32_t window, const UiRect *rect,
                               uint32_t erase);
uint32_t ui_backend_get_rect(uint32_t window, uint32_t client, UiRect *rect);
uint32_t ui_backend_get_window_long(uint32_t window, uint32_t index,
                                    uintptr_t *value);
uint32_t ui_backend_set_window_long(uint32_t window, uint32_t index,
                                    uintptr_t value, uintptr_t *previous);
uint32_t ui_backend_set_window_text(uint32_t window, const char *text);
uint32_t ui_backend_create_menu(uint32_t popup, uint32_t *menu);
uint32_t ui_backend_destroy_menu(uint32_t menu);
uint32_t ui_backend_append_menu(uint32_t menu, uint32_t flags, uint32_t item,
                                const char *text);
uint32_t ui_backend_set_menu(uint32_t window, uint32_t menu);
uint32_t ui_backend_get_menu(uint32_t window, uint32_t *menu);
uint32_t ui_backend_modify_menu_state(uint32_t menu, uint32_t item,
                                      uint32_t byPosition, uint32_t mask,
                                      uint32_t flags, uint32_t *previous,
                                      uint32_t *itemId);
uint32_t ui_backend_get_message(UiMessage *message);
uint32_t ui_backend_peek_message(UiMessage *message, uint32_t remove);
/* Waits until a message is queued (not removed); UI_STATUS_TIMEOUT after
   timeoutMs, UINT32_MAX waits forever. */
uint32_t ui_backend_wait_message(uint32_t timeoutMs);
uint32_t ui_backend_post_message(uint32_t window, uint32_t message,
                                 uint32_t wParam, uint32_t lParam);
uint32_t ui_backend_set_focus(uint32_t window);
uint32_t ui_backend_remove_menu_item(uint32_t menu, uint32_t item,
                                     uint32_t byPosition, uint32_t *itemId);
uint32_t ui_backend_set_capture(uint32_t window);
uint32_t ui_backend_release_capture(void);
/* Cursor (USER 430-434, 438), screen coordinates. rect NULL releases the clip. */
uint32_t ui_backend_set_cursor_pos(int32_t x, int32_t y);
uint32_t ui_backend_get_cursor_pos(int32_t *x, int32_t *y);
uint32_t ui_backend_clip_cursor(const UiRect *rect);
uint32_t ui_backend_get_clip_cursor(UiRect *rect);
uint32_t ui_backend_show_cursor(uint32_t show, int32_t *count);
uint32_t ui_backend_set_cursor_shape(uint32_t mode, uint32_t hotX,
                                     uint32_t hotY, uint32_t width,
                                     uint32_t height, const uint8_t *andMask,
                                     const uint8_t *xorMask, uint32_t planeBytes);
/* Milliseconds since an arbitrary start; ui_backend_sleep waits up to ms. */
uint32_t ui_backend_tick_ms(void);
void ui_backend_sleep(uint32_t ms);

/* Threads and kernel wait objects (PROC syscalls). */
uint32_t ui_backend_create_thread(uintptr_t entry, uintptr_t parameter, uint32_t stackSize,
                                  uint32_t *handle, uint32_t *threadId);
__attribute__((noreturn)) void ui_backend_exit_thread(uint32_t code);
uint32_t ui_backend_thread_exit_code(uint32_t handle, uint32_t *code);
uint32_t ui_backend_set_thread_priority(uint32_t handle, int32_t priority);
uint32_t ui_backend_thread_priority(uint32_t handle, int32_t *priority);
uint32_t ui_backend_current_thread_id(void);
uint32_t ui_backend_wait_object(uint32_t handle, uint32_t timeoutMs);
uint32_t ui_backend_create_mutex(const char *name, uint32_t initialOwner, uint32_t *handle, uint32_t *existed);
uint32_t ui_backend_open_mutex(const char *name, uint32_t *handle);
uint32_t ui_backend_release_mutex(uint32_t handle);

typedef struct UiSymbol { /* Elf32_Sym */
  uint32_t name, value, size;
  uint8_t info, other;
  uint16_t section;
} UiSymbol;
typedef struct UiModule {
  uintptr_t base, bias;
  const char *path;
  const UiSymbol *symbols;
  uint32_t symbolCount;
  const char *strings;
  uint32_t stringsSize;
} UiModule;
/* Module 0 is the program; fails past the last one. */
int ui_backend_module(uint32_t index, UiModule *module);
/* Results of loading and unloading; the values of UNDOS_LOAD_* in undos/abi.h. */
enum {
  UI_LOAD_OK,
  UI_LOAD_NOT_FOUND,
  UI_LOAD_INVALID_IMAGE,
  UI_LOAD_MISSING_DEPENDENCY,
  UI_LOAD_UNRESOLVED_SYMBOL,
  UI_LOAD_NO_RESOURCES,
  UI_LOAD_BUSY
};
/* The path is absolute. Modules are counted: loading one again adds a use. */
uint32_t ui_backend_load_module(const char *path, uintptr_t *base);
uint32_t ui_backend_unload_module(uintptr_t base);
uint32_t ui_backend_current_process_id(void);
__attribute__((noreturn)) void ui_backend_exit_process(uint32_t code);
uint32_t ui_backend_terminate_process(uint32_t handle, uint32_t code);
uint32_t ui_backend_processor_count(void);
/* The CPUID signature: stepping in bits 0-3, model 4-7, family 8-11. Without
   CPUID only the family is set, to 3 or 4. */
uint32_t ui_backend_processor_signature(void);
/* A NULL class or title matches every window. */
uint32_t ui_backend_find_window(const char *className, const char *title, uint32_t *window);
uint32_t ui_backend_create_event(uint32_t manualReset, uint32_t initialState, uint32_t *handle);
uint32_t ui_backend_set_event(uint32_t handle);
uint32_t ui_backend_reset_event(uint32_t handle);
uint32_t ui_backend_close_handle(uint32_t handle);

/* File system (kernel32 layer). Paths are absolute UnDOS paths. */
enum { UI_FILE_MOVE, UI_FILE_DELETE, UI_FILE_MKDIR };
uint32_t ui_backend_file_open(const char *path, uint32_t *handle);
uint32_t ui_backend_file_open_rename(const char *path, uint32_t *handle);
uint32_t ui_backend_file_open_metadata(const char *path, uint32_t *handle);
uint32_t ui_backend_file_create(const char *path, uint32_t *handle);
enum { UI_FILE_READ = 1, UI_FILE_WRITE = 2, UI_FILE_CREATE = 4, UI_FILE_EXCLUSIVE = 8 };
uint32_t ui_backend_file_open_mode(const char *path, uint32_t mode, uint32_t *handle);
/* origin: 0 start, 1 current, 2 end. Fails for handles that are not files. */
uint32_t ui_backend_file_seek(uint32_t handle, int64_t offset, uint32_t origin, uint64_t *position);
uint32_t ui_backend_file_set_end(uint32_t handle, uint64_t end);
uint32_t ui_backend_file_read(uint32_t handle, void *buffer, uint32_t *size);
uint32_t ui_backend_file_write(uint32_t handle, const void *buffer, uint32_t size,
                               uint32_t *written);
uint32_t ui_backend_file_sync(uint32_t handle);
/* Serial control codes and payloads; windows_backend.c checks them against
   the syscall headers. */
enum {
  UI_SERIAL_CONFIGURE = 0x0500, UI_SERIAL_GET_CONFIG, UI_SERIAL_SET_FLOW,
  UI_SERIAL_SET_LINES, UI_SERIAL_GET_MODEM, UI_SERIAL_SET_TIMEOUTS,
  UI_SERIAL_GET_TIMEOUTS, UI_SERIAL_PURGE, UI_SERIAL_SET_BREAK, UI_SERIAL_GET_STATUS
};
enum { UI_SERIAL_FLOW_NONE, UI_SERIAL_FLOW_RTS_CTS, UI_SERIAL_FLOW_XON_XOFF };
typedef struct { uint32_t baud; uint8_t data_bits, stop_bits, parity; } UiSerialConfig;
typedef struct { uint8_t dtr, rts; } UiSerialLines;
typedef struct { uint8_t cts, dsr, ri, dcd; } UiSerialModem;
typedef struct { uint8_t rx, tx; } UiSerialPurge;
typedef struct {
  uint32_t errors, rx_queued, rx_capacity, flow, tx_held;
  uint8_t dtr, rts;
} UiSerialStatus;
/* output_size: capacity in, bytes written out; both may be NULL. */
uint32_t ui_backend_device_control(uint32_t handle, uint32_t code, const void *input,
                                   uint32_t input_size, void *output, uint32_t *output_size);
uint32_t ui_backend_file_close(uint32_t handle);
/* Times are packed FAT/DOS stamps, (date << 16) | time; 0 when unknown. */
typedef struct UiFileInfo {
  uint64_t size;
  uint32_t attributes, creationTime, lastAccessTime, lastWriteTime;
} UiFileInfo;
typedef struct UiBasicFileInfo {
  uint32_t attributes;
  uint64_t creationTime, lastAccessTime, lastWriteTime;
} UiBasicFileInfo;
uint32_t ui_backend_file_set_basic(uint32_t handle, uint32_t fields, const UiBasicFileInfo *info);
uint32_t ui_backend_file_move(uint32_t source, uint32_t destination, const char *name, uint32_t flags);
uint32_t ui_backend_file_delete(uint32_t handle);
/* found=0 at the end; name receives at most capacity bytes incl. NUL. */
uint32_t ui_backend_file_read_directory(uint32_t handle, uint32_t index,
                                        char *name, uint32_t capacity,
                                        UiFileInfo *info, uint32_t *found);
uint32_t ui_backend_file_information(uint32_t handle, UiFileInfo *info);
uint32_t ui_backend_file_operate(uint32_t operation, const char *source,
                                 const char *destination);
uint32_t ui_backend_file_set_attributes(const char *path, uint32_t attributes);
/* found=0 at the end; name receives at most capacity bytes incl. NUL. */
uint32_t ui_backend_query_mount(uint32_t index, char *name, uint32_t capacity,
                                uint32_t *found);
enum { UI_VOLUME_READ_ONLY = 1u, UI_VOLUME_CASE_PRESERVED = 2u };
uint32_t ui_backend_volume_information(const char *mountPoint, char *label,
                                       uint32_t labelCapacity, char *fileSystem,
                                       uint32_t fileSystemCapacity,
                                       uint32_t *serial, uint32_t *maxComponent,
                                       uint32_t *flags);
uint32_t ui_backend_create_process(const char *path, const char *arguments);
uint32_t ui_backend_create_display_dc(uint32_t *dc);
uint32_t ui_backend_get_display_size(uint32_t dc, uint32_t *width,
                                     uint32_t *height);
uint32_t ui_backend_delete_dc(uint32_t dc);
uint32_t ui_backend_begin_paint(uint32_t window, uint32_t *dc,
                                UiPaintInfo *paint);
uint32_t ui_backend_end_paint(uint32_t window, uint32_t dc);
uint32_t ui_backend_get_dc(uint32_t window, uint32_t *dc);
uint32_t ui_backend_release_dc(uint32_t window, uint32_t dc);
uint32_t ui_backend_set_draw_colors(uint32_t dc, uint32_t foreground,
                                    uint32_t background, uint32_t opaque);
uint32_t ui_backend_fill_rectangle(uint32_t dc, int32_t left, int32_t top,
                                   int32_t right, int32_t bottom);
uint32_t ui_backend_move_to(uint32_t dc, int32_t x, int32_t y);
uint32_t ui_backend_line_to(uint32_t dc, int32_t x, int32_t y);
uint32_t ui_backend_create_memory_dc(uint32_t *dc);
/* Pixels are top-down BGRA (ARGB32); pixels may be NULL. */
uint32_t ui_backend_create_bitmap(uint32_t width, uint32_t height,
                                  const uint8_t *pixels, uint32_t length,
                                  uint32_t *bitmap);
uint32_t ui_backend_create_dib_section(uint32_t width, uint32_t height,
                                       uint32_t topDown,
                                       const uint32_t *palette,
                                       uint32_t *bitmap, void **bits);
uint32_t ui_backend_set_dib_color_table(uint32_t dc, uint32_t start,
                                        const uint32_t *colors,
                                        uint32_t entries, uint32_t *written);
/* USER system palette policy. window is the DC's window (non-zero). */
uint32_t ui_backend_realize_palette(uint32_t window, const uint32_t *colors,
                                    uint32_t entries, uint32_t background,
                                    uint32_t *mapped);
uint32_t ui_backend_set_system_palette_use(uint32_t window, uint32_t use,
                                           uint32_t *previous);
uint32_t ui_backend_get_system_palette_use(uint32_t *use);
typedef struct UiDeviceCaps {
  uint32_t width;
  uint32_t height;
  uint32_t bitsPerPixel;
  uint32_t paletteSize;    /* 0: not a palette device */
  uint32_t reservedColors; /* fixed entries under SYSPAL_STATIC */
} UiDeviceCaps;
uint32_t ui_backend_get_device_caps(uint32_t dc, UiDeviceCaps *caps);
uint32_t ui_backend_set_bitmap_bits(uint32_t bitmap, const uint8_t *pixels,
                                    uint32_t length);
uint32_t ui_backend_get_bitmap_bits(uint32_t bitmap, uint8_t *pixels,
                                    uint32_t length);
uint32_t ui_backend_select_bitmap(uint32_t dc, uint32_t bitmap);
uint32_t ui_backend_delete_bitmap(uint32_t bitmap);
uint32_t ui_backend_bit_blt(uint32_t dst, int32_t x, int32_t y, uint32_t width,
                            uint32_t height, uint32_t src, int32_t srcX,
                            int32_t srcY);
uint32_t ui_backend_stretch_blt(uint32_t dst, int32_t x, int32_t y,
                                uint32_t dstWidth, uint32_t dstHeight,
                                uint32_t src, int32_t srcX, int32_t srcY,
                                uint32_t srcWidth, uint32_t srcHeight,
                                uint32_t mode);
uint32_t ui_backend_acquire_font(uint32_t source, uint32_t fallback,
                                 uint32_t *font, uint32_t *generation);
uint32_t ui_backend_get_font_descriptor(uint32_t font, UiFontDescriptor *descriptor);
uint32_t ui_backend_create_font_indirect(const UiFontDescriptor *descriptor,
                                         uint32_t basis, uint32_t *font,
                                         uint32_t *generation);
uint32_t ui_backend_close_font(uint32_t font);
uint32_t ui_backend_select_font(uint32_t dc, uint32_t font,
                                uint32_t *previous);
uint32_t ui_backend_set_font_text_format(uint32_t font, uint32_t style,
                                         uint32_t layout, uint32_t repertoire);
uint32_t ui_backend_get_font_metrics(uint32_t font, UiTextMetrics *metrics);
uint32_t ui_backend_measure_text(uint32_t font, const char *text,
                                 UiTextExtent *extent);
uint32_t ui_backend_draw_text(uint32_t dc, int32_t x, int32_t y,
                              const char *text);

#ifdef __cplusplus
}
#endif

#endif
