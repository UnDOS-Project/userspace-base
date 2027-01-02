#pragma once

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <windows.h>
#include <commdlg.h>
#include <undosgui/extensions.h>

#include "private/backend.h"
#include "private/font_mapping.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <map>
#include <set>

namespace {
extern "C" void undosgui_test_reset(void);
extern "C" void undosgui_ui_test_reset(void);
extern "C" void undosgui_test_reset_menu(void);
extern "C" void undosgui_font_test_reset(void);
extern "C" void undosgui_test_track_dc(uint32_t handle, uint32_t window);
extern "C" BOOL ui_font_clone(UNDOS_FONT font, UNDOS_FONT *clone);

enum class Operation {
  None,
  RegisterClass,
  CreateWindow,
  DestroyWindow,
  ShowWindow,
  MoveWindow,
  SetMenu,
  SetLong,
  SetText,
  AppendMenu,
  GetMessage,
  PeekMessage,
  BeginPaint,
  EndPaint,
  SetColors,
  AcquireFont,
  GetFontDescriptor,
  CreateFontIndirect,
  CloseFont,
  SelectFont,
  SetFontTextFormat,
  GetFontMetrics,
  MeasureText,
  DrawText,
  SetFocus,
  CreateDIBSection,
  SetDIBColorTable,
  RealizePalette,
  SetSystemPaletteUse,
  GetDeviceCaps,
  StretchBlt,
  CreateDisplayDc,
  GetDisplaySize,
  DeleteDisplayDc,
  SetCursorPos,
  ClipCursor,
  ShowCursor,
  SetCursorShape
};

struct NativeWindow {
  uint32_t style{};
  uint32_t userData{};
  uint32_t parent{};
};

struct FontFormatState {
  uint32_t style{UNDOS_TEXT_REGULAR};
  uint32_t layout{UNDOS_TEXT_PROPORTIONAL};
  uint32_t repertoire{UNDOS_TEXT_BASIC};
};

Operation failOperation{};
uint32_t failStatus{UI_STATUS_INVALID_ARGUMENT};
std::string failCreateClass;
uint32_t nextWindow{10};
uint32_t nextDc{0x10001};
uint32_t nextMenu{20};
uint32_t lastRegisteredBackground{};
uintptr_t lastRegisteredProcedure{};
std::string lastClassName, lastTitle, lastSetTitle, lastMenuText;
uint32_t lastCreateStyle{}, lastCreateParent{}, lastCreateUserData{};
uint32_t lastShowCommand{}, lastPeekRemove{}, lastMenuFlags{}, lastMenuItem{};
std::array<int32_t, 4> lastMove{};
uint32_t moveCalls{};
uint32_t failMoveCall{}, failMoveStatus{UI_STATUS_RETRY};
UiRect backendWindowRect{0, 0, 33, 44};
UiRect backendClientRect{1, 2, 31, 42};
uint32_t lastForeground{}, lastBackground{}, lastOpaque{};
uint32_t lastInvalidatedErase{};
UiRect lastInvalidatedRect{};
bool lastInvalidatedWhole{};
uint32_t lastPostedWindow{}, lastPostedMessage{}, lastPostedWParam{}, lastPostedLParam{};
uint32_t postCalls{};
uint32_t focusCalls{}, lastFocused{};
uint32_t failFocusCall{}, failFocusStatus{UI_STATUS_RETRY};
uint32_t acquireFontCalls{};
uint32_t nextFont{};
uint32_t sourceFontGeneration{9};
uint32_t createFontCalls{}, lastFontBasis{};
bool failFontAllocation{};
std::unordered_map<uint32_t, UiFontDescriptor> fontDescriptors;
std::unordered_map<uint32_t, uint32_t> fontReferences;
uint32_t displayCreateCalls{}, displayQueryCalls{}, displayDeleteCalls{};
uint32_t displayToken{}, displayWidth{640}, displayHeight{480};
bool changeDisplayOnMessage{};
uint32_t changedDisplayWidth{}, changedDisplayHeight{};
bool variableTextMetrics{};
// Text measured with any font generation other than 9 is twice as wide.
bool changedFontTextIsWider{};
uint32_t lastEndWindow{}, lastEndDc{}, endCalls{}, beginCalls{};
uint32_t lastClosedFont{};
uint32_t registerCalls{}, createCalls{}, destroyCalls{}, showCalls{}, setMenuCalls{};
uint32_t setTextCalls{};
uint32_t closeFontCalls{}, selectFontCalls{}, drawCalls{}, fontMeasureCalls{};
uint32_t selectFontAttempts{};
std::set<uint32_t> failSelectFontAttempts;
uint32_t setTextFormatCalls{}, lastTextStyle{}, lastTextLayout{},
    lastTextRepertoire{};
uint32_t selectedToken{};
bool selectedTokenValid{};
uint32_t returnedPreviousFont{UINT32_MAX};
uint32_t forcedDestroyStatus{};
uint32_t cleanupEndStatus{};
uint32_t cleanupFontStatus{};
uint32_t closeFontStatusOnEndPaint{};
uint32_t failCloseFontCall{};
uint32_t failCloseFontStatus{UI_STATUS_OUT_OF_MEMORY};
std::array<uint32_t, 4> longRequest{};
std::vector<UiMessage> queue;
std::vector<UiMessage> scriptedMenuMessages;
std::vector<UiMessage> scriptedDialogMessages;
std::vector<std::string> drawnStrings;
std::vector<uint32_t> drawnFontLayouts;
std::vector<uint32_t> drawnFontGenerations;
std::vector<std::array<int32_t, 6>> gdiOps;
std::unordered_map<uint32_t, FontFormatState> fontFormats;
std::unordered_map<uint32_t, uint32_t> dcFonts;
std::unordered_map<uint32_t, FontFormatState> dcFontFormats;
std::unordered_map<uint32_t, UiFontDescriptor> dcFontDescriptors;
std::unordered_map<uint32_t, std::vector<uint8_t>> fakeBitmaps;
std::unordered_map<uint32_t, uint32_t> memoryDcBitmaps;
std::set<uint32_t> fakeDibSections;
std::vector<uint32_t> lastDibPalette;
uint32_t lastDibPaletteStart{};
std::vector<uint32_t> lastSystemPalette;
uint32_t lastSystemPaletteWindow{};
uint32_t lastPaletteBackground{};
uint32_t realizeCalls{};
uint32_t systemPaletteUse{1};
uint32_t fakePaletteSize{256};
std::vector<std::array<int32_t, 8>> blits;
std::vector<std::array<int32_t, 11>> stretchBlits;
uint32_t nextBitmap{0x30001};
uint32_t failDeleteStatus{};
std::vector<uint32_t> menuHandles;
std::unordered_map<uint32_t, std::vector<std::pair<uint32_t, uint32_t>>> fakeMenus;
std::vector<uint32_t> destroyRequests;
std::vector<std::array<int32_t, 4>> moveRequests;
struct CreateRequest {
  std::string className, title;
  int32_t x, y, width, height;
};
std::vector<CreateRequest> createRequests;
std::unordered_map<uint32_t, NativeWindow> nativeWindows;
bool recursiveDestroyResult{};
bool operationAfterDestroyResult{};
uint32_t destroyCallbackCalls{};
HWND parentToDestroyFromChild{};
bool nestedParentDestroyResult{};
uint32_t ownerCharCalls{};
uint32_t ownerCommandCalls{}, ownerMouseCalls{}, unrelatedMessageCalls{};
uint32_t ownerSystemCommandCalls{}, ownerCloseCalls{};
UNDOS_UI_CONTEXT *nestedDialogContext{};
DWORD nestedDialogError{}, nestedDialogStatus{};

uint32_t status(Operation operation) {
  if (failOperation != operation) return UI_STATUS_OK;
  failOperation = Operation::None;
  return failStatus;
}

uint32_t fakeTicks = 0;
int waitMessageCalls = 0;
uint32_t lastWaitTimeout = 0;
uint32_t fakeCapture = 0;
int32_t fakeCursorX = 0, fakeCursorY = 0;
bool fakeClipped = false, lastClipRelease = false;
UiRect fakeClip{};
int32_t fakeCursorCount = 0;
uint32_t cursorShapeCalls = 0, lastCursorMode = 0, lastCursorHotX = 0,
         lastCursorHotY = 0, lastCursorWidth = 0, lastCursorHeight = 0;
std::vector<uint8_t> lastCursorAndMask, lastCursorXorMask;
struct FakeFile { uint64_t size; uint32_t attributes; uint32_t writeTime = 0; };
std::map<std::string, FakeFile> fakeFiles;
struct FakeMount { std::string path, label, fileSystem; uint32_t serial, flags; };
std::vector<FakeMount> fakeMounts;
std::map<uint32_t, std::string> fakeOpen;
std::map<uint32_t, size_t> fakeOffsets;
std::map<std::string, std::vector<uint8_t>> fakeFileData;
uint32_t fakeNextHandle = 1;
uint32_t fakeReadStatus = UI_STATUS_OK, fakeWriteStatus = UI_STATUS_OK;
uint32_t fakeSyncStatus = UI_STATUS_OK, fakeCreateStatus = UI_STATUS_OK;
uint32_t fakeWriteLimit = UINT32_MAX, fakeSyncCalls = 0;
std::vector<std::array<std::string, 3>> fakeFileOps;
std::vector<std::pair<std::string, std::string>> fakeProcesses;
void resetBackend() {
  undosgui_test_reset();
  undosgui_ui_test_reset();
  undosgui_test_reset_menu();
  undosgui_font_test_reset();
  fakeMenus.clear();
  failOperation = Operation::None;
  failStatus = UI_STATUS_INVALID_ARGUMENT;
  failCreateClass.clear();
  fakeTicks = 0;
  waitMessageCalls = 0;
  lastWaitTimeout = 0;
  fakeCapture = 0;
  fakeCursorX = fakeCursorY = 0;
  fakeClipped = lastClipRelease = false;
  fakeClip = {};
  fakeCursorCount = 0;
  cursorShapeCalls = lastCursorMode = lastCursorHotX = lastCursorHotY = 0;
  lastCursorWidth = lastCursorHeight = 0;
  lastCursorAndMask.clear();
  lastCursorXorMask.clear();
  fakeFiles = {{"/", {0, 0x10}}};
  fakeMounts = {{"/", "UNDOS", "FAT16", 0x1234ABCDu, UI_VOLUME_CASE_PRESERVED}};
  fakeOpen.clear();
  fakeOffsets.clear();
  fakeFileData.clear();
  fakeReadStatus = fakeWriteStatus = fakeSyncStatus = fakeCreateStatus = UI_STATUS_OK;
  fakeWriteLimit = UINT32_MAX;
  fakeSyncCalls = 0;
  fakeFileOps.clear();
  fakeProcesses.clear();
  nextWindow = 10;
  nextDc = 0x10001;
  nextMenu = 20;
  lastRegisteredBackground = lastCreateStyle = lastCreateParent = 0;
  lastCreateUserData = lastShowCommand = lastPeekRemove = 0;
  lastMenuFlags = lastMenuItem = lastForeground = lastBackground = 0;
  lastMove = {};
  moveCalls = 0;
  failMoveCall = 0;
  failMoveStatus = UI_STATUS_RETRY;
  backendWindowRect = {0, 0, 33, 44};
  backendClientRect = {1, 2, 31, 42};
  lastOpaque = lastEndWindow = lastEndDc = endCalls = beginCalls = 0;
  lastClosedFont = UINT32_MAX;
  registerCalls = createCalls = destroyCalls = showCalls = setMenuCalls = 0;
  setTextCalls = 0;
  lastInvalidatedErase = 0;
  lastInvalidatedRect = {};
  lastInvalidatedWhole = false;
  lastPostedWindow = lastPostedMessage = lastPostedWParam = lastPostedLParam = 0;
  postCalls = 0;
  focusCalls = lastFocused = 0;
  failFocusCall = 0;
  failFocusStatus = UI_STATUS_RETRY;
  acquireFontCalls = 0;
  nextFont = 0;
  sourceFontGeneration = 9;
  createFontCalls = 0;
  lastFontBasis = UINT32_MAX;
  failFontAllocation = false;
  fontDescriptors.clear();
  fontReferences.clear();
  displayCreateCalls = displayQueryCalls = displayDeleteCalls = 0;
  displayToken = 0;
  displayWidth = 640;
  displayHeight = 480;
  changeDisplayOnMessage = false;
  changedDisplayWidth = changedDisplayHeight = 0;
  variableTextMetrics = false;
  changedFontTextIsWider = false;
  closeFontCalls = selectFontCalls = drawCalls = fontMeasureCalls = 0;
  selectFontAttempts = 0;
  failSelectFontAttempts.clear();
  setTextFormatCalls = lastTextStyle = lastTextLayout = lastTextRepertoire = 0;
  selectedToken = 0;
  selectedTokenValid = false;
  returnedPreviousFont = UINT32_MAX;
  forcedDestroyStatus = UI_STATUS_OK;
  cleanupEndStatus = UI_STATUS_OK;
  cleanupFontStatus = UI_STATUS_OK;
  closeFontStatusOnEndPaint = UI_STATUS_OK;
  failCloseFontCall = 0;
  failCloseFontStatus = UI_STATUS_OUT_OF_MEMORY;
  failDeleteStatus = UI_STATUS_OK;
  longRequest = {};
  lastClassName.clear();
  lastTitle.clear();
  lastSetTitle.clear();
  lastMenuText.clear();
  queue.clear();
  scriptedMenuMessages.clear();
  scriptedDialogMessages.clear();
  drawnStrings.clear();
  drawnFontLayouts.clear();
  drawnFontGenerations.clear();
  gdiOps.clear();
  fontFormats.clear();
  dcFonts.clear();
  dcFontFormats.clear();
  dcFontDescriptors.clear();
  fakeBitmaps.clear();
  memoryDcBitmaps.clear();
  fakeDibSections.clear();
  lastDibPalette.clear();
  lastDibPaletteStart = 0;
  lastSystemPalette.clear();
  lastSystemPaletteWindow = 0;
  lastPaletteBackground = 0;
  realizeCalls = 0;
  systemPaletteUse = 1;
  fakePaletteSize = 256;
  blits.clear();
  stretchBlits.clear();
  menuHandles.clear();
  destroyRequests.clear();
  moveRequests.clear();
  createRequests.clear();
  nativeWindows.clear();
  recursiveDestroyResult = true;
  operationAfterDestroyResult = true;
  destroyCallbackCalls = 0;
  ownerCharCalls = 0;
  ownerCommandCalls = ownerMouseCalls = unrelatedMessageCalls = 0;
  ownerSystemCommandCalls = ownerCloseCalls = 0;
  nestedDialogContext = NULL;
  nestedDialogError = nestedDialogStatus = 0;
  parentToDestroyFromChild = nullptr;
  nestedParentDestroyResult = false;
}

LRESULT CALLBACK test_proc(HWND window, UINT message, WPARAM, LPARAM) {
  if (message == WM_DESTROY) {
    ++destroyCallbackCalls;
    recursiveDestroyResult = DestroyWindow(window);
  }
  return 73;
}

LRESULT CALLBACK destroy_parent_from_child_proc(HWND window, UINT message,
                                                 WPARAM, LPARAM) {
  if (message == WM_DESTROY) {
    ++destroyCallbackCalls;
    if (window != parentToDestroyFromChild)
      nestedParentDestroyResult = DestroyWindow(parentToDestroyFromChild);
    else
      recursiveDestroyResult = DestroyWindow(window);
  }
  return 79;
}

LRESULT CALLBACK replacement_proc(HWND, UINT, WPARAM, LPARAM) {
  return 101;
}

LRESULT CALLBACK self_destroy_proc(HWND window, UINT message, WPARAM, LPARAM) {
  if (message == WM_USER) {
    (void)DestroyWindow(window);
    operationAfterDestroyResult = ShowWindow(window, SW_SHOW);
  }
  return 102;
}

LRESULT CALLBACK destroy_on_user_proc(HWND window, UINT message, WPARAM,
                                      LPARAM) {
  if (message == WM_USER) (void)DestroyWindow(window);
  return 103;
}

LRESULT CALLBACK count_owner_char_proc(HWND, UINT message, WPARAM, LPARAM) {
  if (message == WM_CHAR) ++ownerCharCalls;
  return 104;
}

LRESULT CALLBACK dialog_gate_owner_proc(HWND, UINT message, WPARAM, LPARAM) {
  if (message == WM_COMMAND) ++ownerCommandCalls;
  if (message == WM_LBUTTONDOWN) ++ownerMouseCalls;
  return 105;
}

LRESULT CALLBACK unrelated_message_proc(HWND, UINT message, WPARAM, LPARAM) {
  if (message == WM_USER) ++unrelatedMessageCalls;
  return 106;
}

LRESULT CALLBACK system_command_owner_proc(HWND window, UINT message,
                                            WPARAM wParam, LPARAM lParam) {
  if (message == WM_SYSCOMMAND) ++ownerSystemCommandCalls;
  if (message == WM_CLOSE) ++ownerCloseCalls;
  return DefWindowProc(window, message, wParam, lParam);
}

LRESULT CALLBACK nested_dialog_owner_proc(HWND window, UINT message, WPARAM,
                                          LPARAM) {
  if (message == WM_USER) {
    char value[4] = "old";
    UNDOS_DIALOG_FIELD field{"Nested", value, sizeof(value)};
    (void)UndosRunDialog(nestedDialogContext, window, "Nested", "Rejected",
                         &field, 1, TRUE);
    nestedDialogError = GetLastError();
    nestedDialogStatus = UndosGetLastStatus();
  }
  return 107;
}

WNDCLASS test_class(const char *name = "sdk-test") {
  WNDCLASS value{};
  value.lpfnWndProc = test_proc;
  value.lpszClassName = name;
  value.hbrBackground = UNDOS_PALETTE_BRUSH(7);
  return value;
}

void erase_native_window_tree(uint32_t window) {
  std::vector<uint32_t> children;
  for (const auto &[child, record] : nativeWindows)
    if (record.parent == window) children.push_back(child);
  for (uint32_t child : children) erase_native_window_tree(child);
  nativeWindows.erase(window);
}

HWND make_window(const char *name = "sdk-test", DWORD style = 0,
                 HWND parent = nullptr) {
  WNDCLASS klass = test_class(name);
  REQUIRE(RegisterClass(&klass) != 0);
  HWND window = CreateWindow(name, "sdk window", style, 0, 0, 200, 100,
                             parent, nullptr, nullptr, nullptr);
  REQUIRE(window != nullptr);
  return window;
}

HWND make_ui_owner(UNDOS_UI_CONTEXT *context, const char *name,
                   WNDPROC procedure = test_proc) {
  WNDCLASS klass = test_class(name);
  klass.lpfnWndProc = procedure;
  REQUIRE(RegisterClass(&klass) != 0);
  HWND window = CreateWindow(name, "UI owner", 0, 0, 0, 240, 160,
                             nullptr, nullptr, nullptr, nullptr);
  REQUIRE(window);
  REQUIRE(UndosAttachUiContext(window, context));
  return window;
}

LPARAM pack_point(int x, int y) {
  return static_cast<LPARAM>(
      (static_cast<uint32_t>(y) << 16) | (static_cast<uint32_t>(x) & 0xFFFFu));
}

} // namespace

extern "C" void sdk_gui_reset_backend_for_migration() {
  resetBackend();
}

extern "C" void sdk_gui_queue_for_migration(uint32_t window, uint32_t message,
                                             uint32_t wParam, uint32_t lParam) {
  queue.push_back({window, message, wParam, lParam, 0});
}

extern "C" uint32_t sdk_gui_focus_calls() { return focusCalls; }
extern "C" uint32_t sdk_gui_last_focused() { return lastFocused; }
extern "C" uint32_t sdk_gui_display_create_calls() {
  return displayCreateCalls;
}
extern "C" uint32_t sdk_gui_display_query_calls() {
  return displayQueryCalls;
}
extern "C" uint32_t sdk_gui_display_delete_calls() {
  return displayDeleteCalls;
}

extern "C" uint32_t sdk_gui_draw_calls_for_migration() {
  return drawCalls;
}

extern "C" uint32_t sdk_gui_move_calls_for_migration() {
  return moveCalls;
}

extern "C" uint32_t sdk_gui_last_create_parent_for_migration() {
  return lastCreateParent;
}

extern "C" uint32_t sdk_gui_pending_messages_for_migration() {
  return static_cast<uint32_t>(queue.size());
}

extern "C" bool sdk_gui_saw_draw_text_for_migration(const char *text) {
  for (const auto &drawn : drawnStrings)
    if (drawn == text) return true;
  return false;
}

extern "C" void sdk_gui_set_client_size_for_migration(uint32_t width,
                                                        uint32_t height) {
  backendClientRect = {0, 0, static_cast<int32_t>(width),
                       static_cast<int32_t>(height)};
}

extern "C" void sdk_gui_set_display_size_for_migration(uint32_t width,
                                                         uint32_t height) {
  displayWidth = width;
  displayHeight = height;
}

extern "C" void sdk_gui_script_menu_message(uint32_t message, uint32_t wParam,
                                             uint32_t lParam) {
  scriptedMenuMessages.push_back({0, message, wParam, lParam, 0});
}

extern "C" void sdk_gui_script_dialog_message(uint32_t message,
                                               uint32_t wParam,
                                               uint32_t lParam) {
  scriptedDialogMessages.push_back({0, message, wParam, lParam, 0});
}

extern "C" void sdk_gui_change_display_on_message(uint32_t width,
                                                    uint32_t height) {
  changeDisplayOnMessage = true;
  changedDisplayWidth = width;
  changedDisplayHeight = height;
}

extern "C" void sdk_gui_fail_next_register_for_migration() {
  failOperation = Operation::RegisterClass;
  failStatus = UI_STATUS_NOT_FOUND;
}

extern "C" void sdk_gui_fail_create_class_for_migration(const char *name) {
  failCreateClass = name ? name : "";
}

extern "C" void sdk_gui_fail_next_move_for_migration(uint32_t statusValue) {
  failMoveCall = moveCalls + 1;
  failMoveStatus = statusValue;
}

extern "C" void sdk_gui_fail_menu_cleanup_for_migration() {
  returnedPreviousFont = 77;
  sdk_gui_script_menu_message(WM_PAINT, 0, 0);
  sdk_gui_script_menu_message(WM_KEYDOWN, VK_ESCAPE, 0);
  cleanupEndStatus = UI_STATUS_RETRY;
  failCloseFontCall = closeFontCalls + 2;
  failCloseFontStatus = UI_STATUS_OUT_OF_MEMORY;
}

extern "C" void sdk_gui_fail_creation_rollback_for_migration() {
  failOperation = Operation::ShowWindow;
  failStatus = UI_STATUS_RETRY;
  forcedDestroyStatus = UI_STATUS_OUT_OF_MEMORY;
}

extern "C" void sdk_gui_fail_ui_rollback_for_migration() {
  failOperation = Operation::SetFocus;
  failStatus = UI_STATUS_INVALID_ADDRESS;
  forcedDestroyStatus = UI_STATUS_OUT_OF_MEMORY;
}

extern "C" void sdk_gui_fail_next_destroy_for_migration(uint32_t statusValue) {
  forcedDestroyStatus = statusValue;
}

extern "C" uint32_t sdk_gui_destroy_calls_for_migration() {
  return destroyCalls;
}

extern "C" {
void *crt_malloc(size_t size) {
  if (failFontAllocation) return nullptr;
  return std::malloc(size);
}
void crt_free(void *memory) { std::free(memory); }
void crt_thread_exit() {}
void *crt_realloc(void *memory, size_t size) {
  return std::realloc(memory, size);
}

uint32_t ui_backend_register_class(const char *name, uintptr_t procedure,
                                  uint32_t background, uint32_t *atom) {
  ++registerCalls;
  uint32_t result = status(Operation::RegisterClass);
  if (result != UI_STATUS_OK) return result;
  lastClassName = name;
  lastRegisteredProcedure = procedure;
  lastRegisteredBackground = background;
  *atom = 501;
  return UI_STATUS_OK;
}

uint32_t ui_backend_create_window(const char *className, const char *title,
                                  uint32_t style, int32_t x, int32_t y,
                                  int32_t width, int32_t height,
                                  uint32_t parent, uint32_t userData,
                                  uint32_t *window) {
  ++createCalls;
  createRequests.push_back({className, title ? title : "", x, y, width, height});
  if (!failCreateClass.empty() && failCreateClass == className) {
    failCreateClass.clear();
    return UI_STATUS_OUT_OF_MEMORY;
  }
  uint32_t result = status(Operation::CreateWindow);
  if (result != UI_STATUS_OK) return result;
  lastClassName = className;
  lastTitle = title;
  lastCreateStyle = style;
  lastCreateParent = parent;
  lastCreateUserData = userData;
  *window = nextWindow++;
  nativeWindows[*window] = {style, userData, parent};
  auto appendScript = [&](const std::vector<UiMessage> &script) {
    for (UiMessage message : script) {
      message.hwnd = *window;
      queue.push_back(message);
    }
  };
  if (className == std::string("UndosUiMenu")) {
    appendScript(scriptedMenuMessages);
    scriptedMenuMessages.clear();
  }
  if (className == std::string("UndosUiDialog")) {
    appendScript(scriptedDialogMessages);
    scriptedDialogMessages.clear();
  }
  return UI_STATUS_OK;
}

uint32_t ui_backend_destroy_window(uint32_t window) {
  ++destroyCalls;
  destroyRequests.push_back(window);
  if (forcedDestroyStatus != UI_STATUS_OK) {
    uint32_t result = forcedDestroyStatus;
    forcedDestroyStatus = UI_STATUS_OK;
    return result;
  }
  uint32_t result = status(Operation::DestroyWindow);
  if (result == UI_STATUS_OK) erase_native_window_tree(window);
  return result;
}

uint32_t ui_backend_show_window(uint32_t window, uint32_t command) {
  ++showCalls;
  uint32_t result = status(Operation::ShowWindow);
  if (result == UI_STATUS_OK) {
    lastShowCommand = command;
    if (command == UI_SHOW_HIDE) nativeWindows[window].style &= ~UI_WINDOW_VISIBLE;
    else nativeWindows[window].style |= UI_WINDOW_VISIBLE;
  }
  return result;
}

uint32_t ui_backend_move_window(uint32_t, int32_t x, int32_t y, int32_t width,
                                int32_t height) {
  ++moveCalls;
  lastMove = {x, y, width, height};
  moveRequests.push_back(lastMove);
  if (moveCalls == failMoveCall) {
    failMoveCall = 0;
    return failMoveStatus;
  }
  return status(Operation::MoveWindow);
}

uint32_t ui_backend_invalidate(uint32_t, const UiRect *rect, uint32_t erase) {
  lastInvalidatedWhole = rect == nullptr;
  if (rect) lastInvalidatedRect = *rect;
  lastInvalidatedErase = erase;
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_rect(uint32_t, uint32_t client, UiRect *rect) {
  *rect = client ? backendClientRect : backendWindowRect;
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_window_long(uint32_t window, uint32_t index, uintptr_t *value) {
  longRequest[0] = index;
  auto found = nativeWindows.find(window);
  if (found == nativeWindows.end()) return UI_STATUS_INVALID_ARGUMENT;
  *value = index == UI_WINDOW_STYLE ? found->second.style : found->second.userData;
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_window_long(uint32_t window, uint32_t index, uintptr_t value,
                                    uintptr_t *previous) {
  uint32_t result = status(Operation::SetLong);
  if (result != UI_STATUS_OK) return result;
  longRequest = {index, static_cast<uint32_t>(value), 0, 0};
  auto found = nativeWindows.find(window);
  if (found == nativeWindows.end()) return UI_STATUS_INVALID_ARGUMENT;
  if (index == UI_WINDOW_STYLE) {
    *previous = found->second.style;
    found->second.style = static_cast<uint32_t>(value);
  } else {
    *previous = found->second.userData;
    found->second.userData = value;
  }
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_window_text(uint32_t, const char *text) {
  ++setTextCalls;
  uint32_t result = status(Operation::SetText);
  if (result == UI_STATUS_OK) lastSetTitle = text;
  return result;
}

uint32_t ui_backend_create_menu(uint32_t, uint32_t *menu) {
  *menu = nextMenu++;
  menuHandles.push_back(*menu);
  return UI_STATUS_OK;
}

uint32_t ui_backend_destroy_menu(uint32_t) { return UI_STATUS_OK; }

uint32_t ui_backend_append_menu(uint32_t menu, uint32_t flags, uint32_t item,
                                const char *text) {
  uint32_t result = status(Operation::AppendMenu);
  if (result == UI_STATUS_OK) {
    fakeMenus[menu].push_back({flags, item});
    lastMenuFlags = flags;
    lastMenuItem = item;
    lastMenuText = text;
  }
  return result;
}

uint32_t ui_backend_set_menu(uint32_t, uint32_t) {
  ++setMenuCalls;
  return status(Operation::SetMenu);
}
static std::pair<uint32_t, uint32_t> *fake_menu_command(uint32_t menu,
                                                       uint32_t command) {
  auto found = fakeMenus.find(menu);
  if (found == fakeMenus.end()) return nullptr;
  for (auto &entry : found->second) {
    if (entry.first & UI_MENU_SEPARATOR) continue;
    if (entry.first & UI_MENU_POPUP) {
      if (auto *nested = fake_menu_command(entry.second, command)) return nested;
    } else if (entry.second == command) {
      return &entry;
    }
  }
  return nullptr;
}

uint32_t ui_backend_modify_menu_state(uint32_t menu, uint32_t item,
                                      uint32_t byPosition, uint32_t mask,
                                      uint32_t flags, uint32_t *previous,
                                      uint32_t *itemId) {
  auto found = fakeMenus.find(menu);
  if (found == fakeMenus.end() &&
      std::find(menuHandles.begin(), menuHandles.end(), menu) == menuHandles.end())
    return UI_STATUS_INVALID_ARGUMENT;
  std::pair<uint32_t, uint32_t> *entry = nullptr;
  if (byPosition) {
    if (found == fakeMenus.end() || item >= found->second.size())
      return UI_STATUS_NOT_FOUND;
    entry = &found->second[item];
  } else {
    entry = fake_menu_command(menu, item);
    if (!entry) return UI_STATUS_NOT_FOUND;
  }
  *previous = entry->first;
  *itemId = entry->second;
  if (mask && (entry->first & UI_MENU_SEPARATOR)) return UI_STATUS_INVALID_ARGUMENT;
  entry->first = (entry->first & ~mask) | flags;
  return UI_STATUS_OK;
}

uint32_t ui_backend_remove_menu_item(uint32_t menu, uint32_t item,
                                     uint32_t byPosition, uint32_t *itemId) {
  auto found = fakeMenus.find(menu);
  if (found == fakeMenus.end()) return UI_STATUS_NOT_FOUND;
  auto &entries = found->second;
  for (size_t i = 0; i < entries.size(); ++i) {
    const bool match = byPosition ? i == item
                                  : !(entries[i].first & UI_MENU_SEPARATOR) &&
                                        entries[i].second == item;
    if (!match) continue;
    *itemId = entries[i].second;
    entries.erase(entries.begin() + static_cast<long>(i));
    return UI_STATUS_OK;
  }
  return UI_STATUS_NOT_FOUND;
}
// Like the compositor, post WM_CAPTURECHANGED to the window losing capture.
static void fake_capture(uint32_t window) {
  if (fakeCapture && fakeCapture != window)
    queue.push_back({fakeCapture, WM_CAPTURECHANGED, 0, window, 0});
  fakeCapture = window;
}
uint32_t ui_backend_set_capture(uint32_t window) {
  fake_capture(window);
  return UI_STATUS_OK;
}
uint32_t ui_backend_release_capture(void) {
  fake_capture(0);
  return UI_STATUS_OK;
}
// Screen coordinates on a displayWidth x displayHeight desktop.
uint32_t ui_backend_set_cursor_pos(int32_t x, int32_t y) {
  if (const auto failed = status(Operation::SetCursorPos)) return failed;
  fakeCursorX = x;
  fakeCursorY = y;
  return UI_STATUS_OK;
}
uint32_t ui_backend_get_cursor_pos(int32_t *x, int32_t *y) {
  *x = fakeCursorX;
  *y = fakeCursorY;
  return UI_STATUS_OK;
}
uint32_t ui_backend_clip_cursor(const UiRect *rect) {
  if (const auto failed = status(Operation::ClipCursor)) return failed;
  lastClipRelease = rect == nullptr;
  fakeClipped = rect != nullptr;
  if (rect) fakeClip = *rect;
  return UI_STATUS_OK;
}
uint32_t ui_backend_get_clip_cursor(UiRect *rect) {
  *rect = fakeClipped ? fakeClip
                      : UiRect{0, 0, static_cast<int32_t>(displayWidth),
                               static_cast<int32_t>(displayHeight)};
  return UI_STATUS_OK;
}
uint32_t ui_backend_show_cursor(uint32_t show, int32_t *count) {
  if (const auto failed = status(Operation::ShowCursor)) return failed;
  fakeCursorCount += show ? 1 : -1;
  *count = fakeCursorCount;
  return UI_STATUS_OK;
}
uint32_t ui_backend_set_cursor_shape(uint32_t mode, uint32_t hotX,
                                     uint32_t hotY, uint32_t width,
                                     uint32_t height, const uint8_t *andMask,
                                     const uint8_t *xorMask, uint32_t planeBytes) {
  if (const auto failed = status(Operation::SetCursorShape)) return failed;
  ++cursorShapeCalls;
  lastCursorMode = mode;
  lastCursorHotX = hotX;
  lastCursorHotY = hotY;
  lastCursorWidth = width;
  lastCursorHeight = height;
  if (planeBytes) {
    lastCursorAndMask.assign(andMask, andMask + planeBytes);
    lastCursorXorMask.assign(xorMask, xorMask + planeBytes);
  } else {
    lastCursorAndMask.clear();
    lastCursorXorMask.clear();
  }
  return UI_STATUS_OK;
}
uint32_t ui_backend_tick_ms(void) { return fakeTicks; }
void ui_backend_sleep(uint32_t ms) { fakeTicks += ms ? ms : 1; }

struct FakeEvent {
  bool manual = false;
  bool signalled = false;
};
std::map<uint32_t, FakeEvent> fakeEvents;
std::map<uint32_t, uint32_t> fakeThreadExit;// handle -> exit code (absent: running)
std::set<uint32_t> fakeThreads;
uint32_t fakeNextKernelHandle = 0x500;
uintptr_t lastThreadEntry = 0, lastThreadParameter = 0;
uint32_t lastThreadStack = 0;
uint32_t fakeThreadId = 7;
uint32_t windowDcCalls = 0, windowDcReleases = 0, lastReleasedDc = 0;
uint32_t windowDcStatus = UI_STATUS_OK;

uint32_t ui_backend_create_thread(uintptr_t entry, uintptr_t parameter, uint32_t stackSize,
                                  uint32_t *handle, uint32_t *threadId) {
  if (stackSize > 0x100000u) return UI_STATUS_OUT_OF_MEMORY;
  lastThreadEntry = entry;
  lastThreadParameter = parameter;
  lastThreadStack = stackSize;
  *handle = fakeNextKernelHandle++;
  *threadId = 40 + *handle;
  fakeThreads.insert(*handle);
  return UI_STATUS_OK;
}
void ui_backend_exit_thread(uint32_t) { std::abort(); }
uint32_t ui_backend_thread_exit_code(uint32_t handle, uint32_t *code) {
  if (!fakeThreads.count(handle)) return UI_STATUS_INVALID_ARGUMENT;
  const auto exited = fakeThreadExit.find(handle);
  if (exited == fakeThreadExit.end()) return UI_STATUS_RETRY;
  *code = exited->second;
  return UI_STATUS_OK;
}
struct FakeMutex {
  std::string name;
  uint32_t owner = 0, depth = 0;
  bool abandoned = false;
};
std::map<uint32_t, FakeMutex> fakeMutexes;
std::vector<UiModule> fakeModules;
std::vector<std::string> fakeLoads;
std::string fakeLibrary;
uint32_t fakeLoadResult = UI_LOAD_OK;
std::map<uint32_t, uint32_t> fakeTerminated;// handle -> exit code once terminated
uint32_t fakeProcessorSignature = 3u << 8;
std::string lastFindClass, lastFindTitle;
bool lastFindHadClass = false, lastFindHadTitle = false;
uint32_t fakeFoundWindow = 0;

uint32_t ui_backend_open_mutex(const char *name, uint32_t *handle) {
  for (const auto &entry : fakeMutexes)
    if (entry.second.name == name) {
      *handle = entry.first;
      return UI_STATUS_OK;
    }
  return UI_STATUS_NOT_FOUND;
}
uint32_t ui_backend_create_mutex(const char *name, uint32_t initialOwner, uint32_t *handle, uint32_t *existed) {
  *existed = ui_backend_open_mutex(name, handle) == UI_STATUS_OK;
  if (*existed) return UI_STATUS_OK;
  *handle = fakeNextKernelHandle++;
  fakeMutexes[*handle] = {name, initialOwner ? fakeThreadId : 0, initialOwner ? 1u : 0u, false};
  return UI_STATUS_OK;
}
uint32_t ui_backend_release_mutex(uint32_t handle) {
  const auto mutex = fakeMutexes.find(handle);
  if (mutex == fakeMutexes.end()) return UI_STATUS_INVALID_ARGUMENT;
  if (!mutex->second.depth || mutex->second.owner != fakeThreadId) return UI_STATUS_ACCESS_DENIED;
  --mutex->second.depth;
  return UI_STATUS_OK;
}
int ui_backend_module(uint32_t index, UiModule *module) {
  if (index >= fakeModules.size()) return 0;
  *module = fakeModules[index];
  return 1;
}
uint32_t ui_backend_load_module(const char *path, uintptr_t *base) {
  fakeLoads.emplace_back(path);
  *base = 0;
  const auto module = std::find_if(fakeModules.begin(), fakeModules.end(),
                                   [&](const UiModule &loaded) { return !std::strcmp(loaded.path, path); });
  if (module != fakeModules.end()) *base = module->base;
  else if (path != fakeLibrary) return UI_LOAD_NOT_FOUND;
  else if (!fakeLoadResult) *base = 0x12000000;
  return *base ? static_cast<uint32_t>(UI_LOAD_OK) : fakeLoadResult;
}
uint32_t ui_backend_unload_module(uintptr_t base) { return base == 0x12000000 ? UI_LOAD_OK : UI_LOAD_NOT_FOUND; }
uint32_t ui_backend_current_process_id(void) { return 12; }
void ui_backend_exit_process(uint32_t) { std::abort(); }
uint32_t ui_backend_terminate_process(uint32_t handle, uint32_t code) {
  if (handle < 0x900) return UI_STATUS_INVALID_ARGUMENT;
  return fakeTerminated.emplace(handle, code).second ? UI_STATUS_OK : UI_STATUS_ACCESS_DENIED;
}
uint32_t ui_backend_processor_count(void) { return 2; }
uint32_t ui_backend_processor_signature(void) { return fakeProcessorSignature; }
uint32_t ui_backend_find_window(const char *className, const char *title, uint32_t *window) {
  lastFindHadClass = className;
  lastFindHadTitle = title;
  lastFindClass = className ? className : "";
  lastFindTitle = title ? title : "";
  *window = fakeFoundWindow;
  return fakeFoundWindow ? UI_STATUS_OK : UI_STATUS_NOT_FOUND;
}
static std::map<uint32_t, int32_t> fakePriorities;
uint32_t ui_backend_set_thread_priority(uint32_t handle, int32_t priority) {
  if (handle != 0xFFFFFFFEu && !fakeThreads.count(handle)) return UI_STATUS_INVALID_ARGUMENT;
  fakePriorities[handle] = priority;
  return UI_STATUS_OK;
}
uint32_t ui_backend_thread_priority(uint32_t handle, int32_t *priority) {
  if (handle != 0xFFFFFFFEu && !fakeThreads.count(handle)) return UI_STATUS_INVALID_ARGUMENT;
  *priority = fakePriorities[handle];
  return UI_STATUS_OK;
}
uint32_t ui_backend_current_thread_id(void) { return fakeThreadId; }
uint32_t ui_backend_wait_object(uint32_t handle, uint32_t) {
  if (fakeThreads.count(handle))
    return fakeThreadExit.count(handle) ? UI_STATUS_OK : UI_STATUS_TIMEOUT;
  if (const auto entry = fakeMutexes.find(handle); entry != fakeMutexes.end()) {
    auto &mutex = entry->second;
    if (mutex.depth && mutex.owner != fakeThreadId) return UI_STATUS_TIMEOUT;
    mutex.owner = fakeThreadId;
    ++mutex.depth;
    return std::exchange(mutex.abandoned, false) ? UI_STATUS_ABANDONED : UI_STATUS_OK;
  }
  const auto event = fakeEvents.find(handle);
  if (event == fakeEvents.end()) return UI_STATUS_INVALID_ARGUMENT;
  if (!event->second.signalled) return UI_STATUS_TIMEOUT;
  if (!event->second.manual) event->second.signalled = false;
  return UI_STATUS_OK;
}
uint32_t ui_backend_create_event(uint32_t manualReset, uint32_t initialState, uint32_t *handle) {
  *handle = fakeNextKernelHandle++;
  fakeEvents[*handle] = {manualReset != 0, initialState != 0};
  return UI_STATUS_OK;
}
uint32_t ui_backend_set_event(uint32_t handle) {
  const auto event = fakeEvents.find(handle);
  if (event == fakeEvents.end()) return UI_STATUS_INVALID_ARGUMENT;
  event->second.signalled = true;
  return UI_STATUS_OK;
}
uint32_t ui_backend_reset_event(uint32_t handle) {
  const auto event = fakeEvents.find(handle);
  if (event == fakeEvents.end()) return UI_STATUS_INVALID_ARGUMENT;
  event->second.signalled = false;
  return UI_STATUS_OK;
}
uint32_t ui_backend_close_handle(uint32_t handle) {
  if (fakeEvents.erase(handle) || fakeThreads.erase(handle) || fakeMutexes.erase(handle)) return UI_STATUS_OK;
  return UI_STATUS_INVALID_ARGUMENT;
}
uint32_t ui_backend_get_dc(uint32_t, uint32_t *dc) {
  if (windowDcStatus != UI_STATUS_OK) return windowDcStatus;
  ++windowDcCalls;
  *dc = nextDc++;
  return UI_STATUS_OK;
}
uint32_t ui_backend_release_dc(uint32_t, uint32_t dc) {
  ++windowDcReleases;
  lastReleasedDc = dc;
  return UI_STATUS_OK;
}

uint32_t ui_backend_file_open(const char *path, uint32_t *handle) {
  if (!fakeFiles.count(path)) return UI_STATUS_NOT_FOUND;
  *handle = fakeNextHandle++;
  fakeOpen[*handle] = path;
  fakeOffsets[*handle] = 0;
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_open_rename(const char *path, uint32_t *handle) {
  return ui_backend_file_open(path, handle);
}
uint32_t ui_backend_file_open_metadata(const char *path, uint32_t *handle) {
  return ui_backend_file_open(path, handle);
}
uint32_t ui_backend_file_create(const char *path, uint32_t *handle) {
  if (fakeCreateStatus != UI_STATUS_OK) return fakeCreateStatus;
  if (fakeFiles.count(path)) return UI_STATUS_UNKNOWN;
  fakeFiles[path] = {0, 0};
  fakeFileData[path].clear();
  return ui_backend_file_open(path, handle);
}
uint32_t ui_backend_file_open_mode(const char *path, uint32_t mode, uint32_t *handle) {
  const bool present = fakeFiles.count(path) != 0;
  if (mode & UI_FILE_CREATE) {
    if (present && (mode & UI_FILE_EXCLUSIVE)) return UI_STATUS_ALREADY_EXISTS;
    if (!present) return ui_backend_file_create(path, handle);
  }
  return ui_backend_file_open(path, handle);
}
uint32_t ui_backend_file_seek(uint32_t handle, int64_t offset, uint32_t origin, uint64_t *position) {
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  const int64_t base = origin == 0 ? 0 : origin == 1 ? static_cast<int64_t>(fakeOffsets[handle])
                                                     : static_cast<int64_t>(fakeFiles[open->second].size);
  if (base + offset < 0) return UI_STATUS_INVALID_SIZE;
  fakeOffsets[handle] = static_cast<decltype(fakeOffsets)::mapped_type>(base + offset);
  *position = static_cast<uint64_t>(base + offset);
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_set_end(uint32_t handle, uint64_t end) {
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  fakeFiles[open->second].size = end;
  fakeFileData[open->second].resize(static_cast<size_t>(end));
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_read(uint32_t handle, void *buffer, uint32_t *size) {
  if (fakeReadStatus != UI_STATUS_OK) return fakeReadStatus;
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  auto &data = fakeFileData[open->second];
  data.resize(static_cast<size_t>(fakeFiles[open->second].size));
  auto &offset = fakeOffsets[handle];
  *size = static_cast<uint32_t>(std::min<size_t>(*size, data.size() - offset));
  if (*size) std::memcpy(buffer, data.data() + offset, *size);
  offset += *size;
  return UI_STATUS_OK;
}
constexpr uint32_t kFakeSerialHandle = 0x5E21;
UiSerialConfig fakeSerialConfig{115200, 8, 1, 0};
UiSerialStatus fakeSerialStatus{0, 0, 4095, 0, 0, 1, 1};
UiSerialModem fakeSerialModem{};
UiSerialPurge fakeSerialPurge{};
COMMTIMEOUTS fakeSerialTimeouts{};
uint32_t fakeSerialBreak = 0;
uint32_t ui_backend_device_control(uint32_t handle, uint32_t code, const void *input,
                                   uint32_t input_size, void *output, uint32_t *output_size) {
  if (handle != kFakeSerialHandle) return UI_STATUS_UNSUPPORTED;
  const auto take = [&](auto &value) {
    if (input_size != sizeof(value)) return UI_STATUS_INVALID_SIZE;
    std::memcpy(&value, input, sizeof(value));
    if (output_size) *output_size = 0;
    return UI_STATUS_OK;
  };
  const auto give = [&](const auto &value) {
    if (*output_size < sizeof(value)) return UI_STATUS_INVALID_SIZE;
    std::memcpy(output, &value, sizeof(value));
    *output_size = sizeof(value);
    return UI_STATUS_OK;
  };
  switch (code) {
    case UI_SERIAL_CONFIGURE: {
      UiSerialConfig config{};
      if (const auto status = take(config); status != UI_STATUS_OK) return status;
      if (!config.baud || config.baud > 115200) return UI_STATUS_INVALID_ARGUMENT;
      fakeSerialConfig = config;
      return UI_STATUS_OK;
    }
    case UI_SERIAL_GET_CONFIG: return give(fakeSerialConfig);
    case UI_SERIAL_SET_FLOW: return take(fakeSerialStatus.flow);
    case UI_SERIAL_SET_LINES: {
      UiSerialLines lines{};
      if (const auto status = take(lines); status != UI_STATUS_OK) return status;
      fakeSerialStatus.dtr = lines.dtr;
      fakeSerialStatus.rts = lines.rts;
      return UI_STATUS_OK;
    }
    case UI_SERIAL_GET_MODEM: return give(fakeSerialModem);
    case UI_SERIAL_SET_TIMEOUTS: return take(fakeSerialTimeouts);
    case UI_SERIAL_GET_TIMEOUTS: return give(fakeSerialTimeouts);
    case UI_SERIAL_PURGE: return take(fakeSerialPurge);
    case UI_SERIAL_SET_BREAK: return take(fakeSerialBreak);
    case UI_SERIAL_GET_STATUS: {
      const auto status = give(fakeSerialStatus);
      if (input_size) fakeSerialStatus.errors = 0;
      return status;
    }
    default: return UI_STATUS_UNSUPPORTED;
  }
}
uint32_t ui_backend_file_write(uint32_t handle, const void *buffer, uint32_t size,
                               uint32_t *written) {
  if (fakeWriteStatus != UI_STATUS_OK) return fakeWriteStatus;
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  *written = std::min(size, fakeWriteLimit);
  auto &offset = fakeOffsets[handle];
  auto &data = fakeFileData[open->second];
  data.resize(offset + *written);
  if (*written) std::memcpy(data.data() + offset, buffer, *written);
  offset += *written;
  fakeFiles[open->second].size = data.size();
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_sync(uint32_t handle) {
  if (!fakeOpen.count(handle)) return UI_STATUS_INVALID_ARGUMENT;
  ++fakeSyncCalls;
  return fakeSyncStatus;
}
uint32_t ui_backend_file_close(uint32_t handle) {
  fakeOffsets.erase(handle);
  return fakeOpen.erase(handle) ? UI_STATUS_OK : UI_STATUS_INVALID_ARGUMENT;
}
static std::vector<std::string> fake_children(const std::string &dir) {
  std::vector<std::string> names;
  const std::string prefix = dir == "/" ? "/" : dir + "/";
  for (const auto &[path, file] : fakeFiles)
    if (path != "/" && path.rfind(prefix, 0) == 0 &&
        path.find('/', prefix.size()) == std::string::npos)
      names.push_back(path.substr(prefix.size()));
  return names;
}
uint32_t ui_backend_file_read_directory(uint32_t handle, uint32_t index,
                                        char *name, uint32_t capacity,
                                        UiFileInfo *info, uint32_t *found) {
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  const auto names = fake_children(open->second);
  *found = index < names.size();
  if (!*found) return UI_STATUS_OK;
  if (names[index].size() + 1 > capacity) return UI_STATUS_INVALID_SIZE;
  std::memcpy(name, names[index].c_str(), names[index].size() + 1);
  const auto prefix = open->second == "/" ? std::string("/") : open->second + "/";
  const auto &file = fakeFiles[prefix + names[index]];
  *info = {file.size, file.attributes, file.writeTime, file.writeTime & 0xFFFF0000u,
           file.writeTime};
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_information(uint32_t handle, UiFileInfo *info) {
  auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  const auto &file = fakeFiles[open->second];
  *info = {file.size, file.attributes, file.writeTime, file.writeTime & 0xFFFF0000u,
           file.writeTime};
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_set_attributes(const char *path, uint32_t attributes) {
  fakeFileOps.push_back({"attrib", path, std::to_string(attributes)});
  auto file = fakeFiles.find(path);
  if (file == fakeFiles.end()) return UI_STATUS_NOT_FOUND;
  if (attributes & ~0x27u || std::string(path) == "/") return UI_STATUS_INVALID_ARGUMENT;
  file->second.attributes = (file->second.attributes & 0x10u) | attributes;
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_set_basic(uint32_t handle, uint32_t fields, const UiBasicFileInfo *info) {
  const auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  if (fields != 1) return UI_STATUS_UNSUPPORTED;
  return ui_backend_file_set_attributes(open->second.c_str(), info->attributes);
}
uint32_t ui_backend_file_move(uint32_t source, uint32_t directory, const char *name, uint32_t flags) {
  const auto src = fakeOpen.find(source), dest = fakeOpen.find(directory);
  if (src == fakeOpen.end() || dest == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  const std::string from = src->second;
  const std::string to = (dest->second == "/" ? dest->second : dest->second + "/") + name;
  if (fakeFiles.count(to)) return flags ? UI_STATUS_UNSUPPORTED : UI_STATUS_ALREADY_EXISTS;
  fakeFileOps.push_back({"move", from, to});
  fakeFiles[to] = fakeFiles[from];
  fakeFileData[to] = fakeFileData[from];
  fakeFileData.erase(from);
  fakeFiles.erase(from);
  src->second = to;
  return UI_STATUS_OK;
}
uint32_t ui_backend_file_delete(uint32_t handle) {
  const auto open = fakeOpen.find(handle);
  if (open == fakeOpen.end()) return UI_STATUS_INVALID_ARGUMENT;
  const std::string path = open->second;
  if (!fakeFiles.erase(path)) return UI_STATUS_NOT_FOUND;
  fakeFileData.erase(path);
  return UI_STATUS_OK;
}
uint32_t ui_backend_query_mount(uint32_t index, char *name, uint32_t capacity,
                                uint32_t *found) {
  *found = index < fakeMounts.size();
  if (!*found) return UI_STATUS_OK;
  const auto &path = fakeMounts[index].path;
  if (path.size() + 1 > capacity) return UI_STATUS_INVALID_SIZE;
  std::memcpy(name, path.c_str(), path.size() + 1);
  return UI_STATUS_OK;
}
uint32_t ui_backend_volume_information(const char *mountPoint, char *label,
                                       uint32_t labelCapacity, char *fileSystem,
                                       uint32_t fileSystemCapacity,
                                       uint32_t *serial, uint32_t *maxComponent,
                                       uint32_t *flags) {
  for (const auto &mount : fakeMounts) {
    if (mount.path != mountPoint) continue;
    if (label) {
      if (mount.label.size() + 1 > labelCapacity) return UI_STATUS_INVALID_SIZE;
      std::memcpy(label, mount.label.c_str(), mount.label.size() + 1);
    }
    if (fileSystem) {
      if (mount.fileSystem.size() + 1 > fileSystemCapacity) return UI_STATUS_INVALID_SIZE;
      std::memcpy(fileSystem, mount.fileSystem.c_str(), mount.fileSystem.size() + 1);
    }
    *serial = mount.serial;
    *maxComponent = 255;
    *flags = mount.flags;
    return UI_STATUS_OK;
  }
  return UI_STATUS_NOT_FOUND;
}
uint32_t ui_backend_file_operate(uint32_t operation, const char *source,
                                 const char *destination) {
  fakeFileOps.push_back({std::to_string(operation), source,
                         destination ? destination : ""});
  switch (operation) {
    case UI_FILE_MOVE:
      fakeFiles[destination] = fakeFiles[source];
      fakeFileData[destination] = fakeFileData[source];
      fakeFileData.erase(source);
      fakeFiles.erase(source);
      break;
    case UI_FILE_DELETE:
      fakeFiles.erase(source);
      fakeFileData.erase(source);
      break;
    case UI_FILE_MKDIR: fakeFiles[source] = {0, 0x10}; break;
  }
  return UI_STATUS_OK;
}
uint32_t ui_backend_create_process(const char *path, const char *arguments) {
  if (!fakeFiles.count(path)) return UI_STATUS_NOT_FOUND;
  fakeProcesses.push_back({path, arguments});
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_menu(uint32_t, uint32_t *menu) {
  *menu = menuHandles.empty() ? 0 : menuHandles.back();
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_message(UiMessage *message) {
  uint32_t result = status(Operation::GetMessage);
  if (result != UI_STATUS_OK) return result;
  if (queue.empty()) return UI_STATUS_TIMEOUT;
  *message = queue.front();
  queue.erase(queue.begin());
  if (message->message == WM_DISPLAYCHANGE && changeDisplayOnMessage) {
    displayWidth = changedDisplayWidth;
    displayHeight = changedDisplayHeight;
    changeDisplayOnMessage = false;
  }
  return UI_STATUS_OK;
}

uint32_t ui_backend_peek_message(UiMessage *message, uint32_t remove) {
  uint32_t result = status(Operation::PeekMessage);
  if (result != UI_STATUS_OK) return result;
  lastPeekRemove = remove;
  if (queue.empty()) return UI_STATUS_TIMEOUT;
  *message = queue.front();
  if (remove) queue.erase(queue.begin());
  return UI_STATUS_OK;
}

uint32_t ui_backend_wait_message(uint32_t timeoutMs) {
  ++waitMessageCalls;
  lastWaitTimeout = timeoutMs;
  if (!queue.empty()) return UI_STATUS_OK;
  // An empty fake queue never fills while waiting: let the timeout elapse.
  if (timeoutMs == UINT32_MAX) return UI_STATUS_TIMEOUT;
  fakeTicks += timeoutMs ? timeoutMs : 1;
  return UI_STATUS_TIMEOUT;
}

uint32_t ui_backend_post_message(uint32_t window, uint32_t message,
                                 uint32_t wParam, uint32_t lParam) {
  ++postCalls;
  lastPostedWindow = window;
  lastPostedMessage = message;
  lastPostedWParam = wParam;
  lastPostedLParam = lParam;
  queue.push_back({window, message, wParam, lParam, 0});
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_focus(uint32_t window) {
  ++focusCalls;
  if (focusCalls == failFocusCall) {
    failFocusCall = 0;
    return failFocusStatus;
  }
  const uint32_t result = status(Operation::SetFocus);
  if (result == UI_STATUS_OK) lastFocused = window;
  return result;
}

uint32_t ui_backend_create_display_dc(uint32_t *dc) {
  ++displayCreateCalls;
  const uint32_t result = status(Operation::CreateDisplayDc);
  if (result == UI_STATUS_OK) *dc = displayToken;
  return result;
}

uint32_t ui_backend_get_display_size(uint32_t, uint32_t *width,
                                     uint32_t *height) {
  ++displayQueryCalls;
  const uint32_t result = status(Operation::GetDisplaySize);
  if (result == UI_STATUS_OK) {
    *width = displayWidth;
    *height = displayHeight;
  }
  return result;
}

uint32_t ui_backend_delete_dc(uint32_t dc) {
  ++displayDeleteCalls;
  if (failDeleteStatus) {
    const uint32_t result = failDeleteStatus;
    failDeleteStatus = UI_STATUS_OK;
    return result;
  }
  const uint32_t result = status(Operation::DeleteDisplayDc);
  if (result == UI_STATUS_OK) {
    memoryDcBitmaps.erase(dc);
    dcFonts.erase(dc);
    dcFontFormats.erase(dc);
    dcFontDescriptors.erase(dc);
  }
  return result;
}

uint32_t ui_backend_begin_paint(uint32_t, uint32_t *dc, UiPaintInfo *paint) {
  uint32_t result = status(Operation::BeginPaint);
  if (result != UI_STATUS_OK) return result;
  ++beginCalls;
  *dc = nextDc++;
  paint->rcPaint = {4, 5, 64, 75};
  paint->erased = 1;
  return UI_STATUS_OK;
}

uint32_t ui_backend_end_paint(uint32_t window, uint32_t dc) {
  ++endCalls;
  lastEndWindow = window;
  lastEndDc = dc;
  uint32_t result = cleanupEndStatus;
  cleanupEndStatus = UI_STATUS_OK;
  if (result == UI_STATUS_OK) result = status(Operation::EndPaint);
  if (result == UI_STATUS_OK &&
      closeFontStatusOnEndPaint != UI_STATUS_OK) {
    cleanupFontStatus = closeFontStatusOnEndPaint;
    closeFontStatusOnEndPaint = UI_STATUS_OK;
  }
  if (result == UI_STATUS_OK) {
    dcFonts.erase(dc);
    dcFontFormats.erase(dc);
    dcFontDescriptors.erase(dc);
  }
  return result;
}

uint32_t ui_backend_set_draw_colors(uint32_t, uint32_t foreground,
                                    uint32_t background, uint32_t opaque) {
  uint32_t result = status(Operation::SetColors);
  if (result == UI_STATUS_OK) {
    lastForeground = foreground;
    lastBackground = background;
    lastOpaque = opaque;
  }
  return result;
}

uint32_t ui_backend_fill_rectangle(uint32_t, int32_t left, int32_t top,
                                   int32_t right, int32_t bottom) {
  gdiOps.push_back({1, left, top, right, bottom,
                    static_cast<int32_t>(lastForeground)});
  return UI_STATUS_OK;
}

uint32_t ui_backend_move_to(uint32_t, int32_t x, int32_t y) {
  gdiOps.push_back({2, x, y, 0, 0, static_cast<int32_t>(lastForeground)});
  return UI_STATUS_OK;
}
uint32_t ui_backend_line_to(uint32_t, int32_t x, int32_t y) {
  gdiOps.push_back({3, x, y, 0, 0, static_cast<int32_t>(lastForeground)});
  return UI_STATUS_OK;
}

uint32_t ui_backend_create_memory_dc(uint32_t *dc) {
  *dc = nextDc++;
  memoryDcBitmaps[*dc] = 0;
  return UI_STATUS_OK;
}

uint32_t ui_backend_create_bitmap(uint32_t width, uint32_t height,
                                  const uint8_t *pixels, uint32_t length,
                                  uint32_t *bitmap) {
  std::vector<uint8_t> bits(static_cast<size_t>(width) * height * 4u);
  if (pixels) std::memcpy(bits.data(), pixels, std::min<size_t>(length, bits.size()));
  *bitmap = nextBitmap++;
  fakeBitmaps[*bitmap] = std::move(bits);
  return UI_STATUS_OK;
}

uint32_t ui_backend_create_dib_section(uint32_t width, uint32_t height,
                                      uint32_t, const uint32_t *palette,
                                      uint32_t *bitmap, void **bits) {
  const uint32_t result = status(Operation::CreateDIBSection);
  if (result != UI_STATUS_OK) return result;
  const uint32_t handle = nextBitmap++;
  fakeBitmaps[handle] = std::vector<uint8_t>(
      ((static_cast<size_t>(width) + 3u) & ~size_t{3}) * height);
  fakeDibSections.insert(handle);
  lastDibPalette.assign(palette, palette + 256);
  *bits = fakeBitmaps[handle].data();
  *bitmap = handle;
  return UI_STATUS_OK;
}

uint32_t ui_backend_realize_palette(uint32_t window, const uint32_t *colors,
                                    uint32_t entries, uint32_t background,
                                    uint32_t *mapped) {
  ++realizeCalls;
  const uint32_t result = status(Operation::RealizePalette);
  if (result != UI_STATUS_OK) return result;
  lastSystemPaletteWindow = window;
  lastPaletteBackground = background;
  if (colors) lastSystemPalette.assign(colors, colors + entries);
  else lastSystemPalette.clear();
  *mapped = background ? 0 : entries;
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_system_palette_use(uint32_t window, uint32_t use,
                                           uint32_t *previous) {
  const uint32_t result = status(Operation::SetSystemPaletteUse);
  if (result != UI_STATUS_OK) return result;
  lastSystemPaletteWindow = window;
  *previous = systemPaletteUse;
  systemPaletteUse = use;
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_system_palette_use(uint32_t *use) {
  *use = systemPaletteUse;
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_device_caps(uint32_t, UiDeviceCaps *caps) {
  const uint32_t result = status(Operation::GetDeviceCaps);
  if (result != UI_STATUS_OK) return result;
  caps->width = displayWidth;
  caps->height = displayHeight;
  caps->bitsPerPixel = fakePaletteSize == 256 ? 8 : fakePaletteSize == 16 ? 4 : 16;
  caps->paletteSize = fakePaletteSize;
  caps->reservedColors = fakePaletteSize == 256 ? 20 : fakePaletteSize;
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_dib_color_table(uint32_t dc, uint32_t start,
                                        const uint32_t *colors,
                                        uint32_t entries, uint32_t *written) {
  const uint32_t result = status(Operation::SetDIBColorTable);
  if (result != UI_STATUS_OK) return result;
  const auto selected = memoryDcBitmaps.find(dc);
  if (selected == memoryDcBitmaps.end() ||
      !fakeDibSections.count(selected->second))
    return UI_STATUS_INVALID_ARGUMENT;
  lastDibPaletteStart = start;
  lastDibPalette.assign(colors, colors + entries);
  *written = entries;
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_bitmap_bits(uint32_t bitmap, const uint8_t *pixels,
                                    uint32_t length) {
  auto found = fakeBitmaps.find(bitmap);
  if (found == fakeBitmaps.end()) return UI_STATUS_INVALID_ARGUMENT;
  std::memcpy(found->second.data(), pixels,
              std::min<size_t>(length, found->second.size()));
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_bitmap_bits(uint32_t bitmap, uint8_t *pixels,
                                    uint32_t length) {
  auto found = fakeBitmaps.find(bitmap);
  if (found == fakeBitmaps.end()) return UI_STATUS_INVALID_ARGUMENT;
  std::memcpy(pixels, found->second.data(),
              std::min<size_t>(length, found->second.size()));
  return UI_STATUS_OK;
}

uint32_t ui_backend_select_bitmap(uint32_t dc, uint32_t bitmap) {
  if (!memoryDcBitmaps.count(dc) || !fakeBitmaps.count(bitmap))
    return UI_STATUS_INVALID_ARGUMENT;
  memoryDcBitmaps[dc] = bitmap;
  return UI_STATUS_OK;
}

uint32_t ui_backend_delete_bitmap(uint32_t bitmap) {
  fakeDibSections.erase(bitmap);
  return fakeBitmaps.erase(bitmap) ? UI_STATUS_OK : UI_STATUS_INVALID_ARGUMENT;
}

uint32_t ui_backend_bit_blt(uint32_t dst, int32_t x, int32_t y, uint32_t width,
                            uint32_t height, uint32_t src, int32_t srcX,
                            int32_t srcY) {
  blits.push_back({static_cast<int32_t>(dst), x, y, static_cast<int32_t>(width),
                   static_cast<int32_t>(height), static_cast<int32_t>(src), srcX,
                   srcY});
  return UI_STATUS_OK;
}

uint32_t ui_backend_stretch_blt(uint32_t dst, int32_t x, int32_t y,
                                uint32_t dstWidth, uint32_t dstHeight,
                                uint32_t src, int32_t srcX, int32_t srcY,
                                uint32_t srcWidth, uint32_t srcHeight,
                                uint32_t mode) {
  const uint32_t result = status(Operation::StretchBlt);
  if (result != UI_STATUS_OK) return result;
  stretchBlits.push_back(
      {static_cast<int32_t>(dst), x, y, static_cast<int32_t>(dstWidth),
       static_cast<int32_t>(dstHeight), static_cast<int32_t>(src), srcX, srcY,
       static_cast<int32_t>(srcWidth), static_cast<int32_t>(srcHeight),
       static_cast<int32_t>(mode)});
  return UI_STATUS_OK;
}

uint32_t ui_backend_acquire_font(uint32_t source, uint32_t fallback, uint32_t *font,
                                 uint32_t *generation) {
  ++acquireFontCalls;
  uint32_t result = status(Operation::AcquireFont);
  if (result != UI_STATUS_OK) return result;
  *font = nextFont++;
  ++fontReferences[*font];
  fontFormats.emplace(*font, FontFormatState{});
  fontDescriptors.emplace(*font, UiFontDescriptor{
      source, fallback, UNDOS_TEXT_REGULAR, UNDOS_TEXT_PROPORTIONAL,
      UNDOS_TEXT_BASIC, sourceFontGeneration});
  *generation = sourceFontGeneration;
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_font_descriptor(uint32_t font, UiFontDescriptor *descriptor) {
  uint32_t result = status(Operation::GetFontDescriptor);
  if (result != UI_STATUS_OK) return result;
  auto found = fontDescriptors.find(font);
  if (found == fontDescriptors.end()) return UI_STATUS_INVALID_ARGUMENT;
  *descriptor = found->second;
  const auto format = fontFormats.find(font);
  if (format != fontFormats.end()) {
    descriptor->style = format->second.style;
    descriptor->layout = format->second.layout;
    descriptor->repertoire = format->second.repertoire;
  }
  return UI_STATUS_OK;
}

uint32_t ui_backend_create_font_indirect(const UiFontDescriptor *descriptor,
                                         uint32_t basis, uint32_t *font,
                                         uint32_t *generation) {
  ++createFontCalls;
  lastFontBasis = basis;
  uint32_t result = status(Operation::CreateFontIndirect);
  if (result != UI_STATUS_OK) return result;
  if (basis != UINT32_MAX) {
    auto found = fontDescriptors.find(basis);
    if (found == fontDescriptors.end() || found->second.source != descriptor->source ||
        (descriptor->generation != UINT32_MAX &&
         descriptor->generation != found->second.generation))
      return UI_STATUS_INVALID_ARGUMENT;
  }
  *font = nextFont++;
  ++fontReferences[*font];
  *generation = basis == UINT32_MAX ? sourceFontGeneration
                                    : fontDescriptors.at(basis).generation;
  UiFontDescriptor newDescriptor = *descriptor;
  newDescriptor.generation = *generation;
  fontDescriptors.emplace(*font, newDescriptor);
  fontFormats.emplace(*font, FontFormatState{
      descriptor->style, descriptor->layout, descriptor->repertoire});
  return UI_STATUS_OK;
}

uint32_t ui_backend_close_font(uint32_t font) {
  ++closeFontCalls;
  lastClosedFont = font;
  if (closeFontCalls == failCloseFontCall) {
    failCloseFontCall = 0;
    return failCloseFontStatus;
  }
  uint32_t result = cleanupFontStatus;
  cleanupFontStatus = UI_STATUS_OK;
  if (result == UI_STATUS_OK) result = status(Operation::CloseFont);
  if (result == UI_STATUS_OK) {
    auto refs = fontReferences.find(font);
    if (refs == fontReferences.end() || --refs->second == 0) {
      if (refs != fontReferences.end()) fontReferences.erase(refs);
      fontFormats.erase(font);
      fontDescriptors.erase(font);
    }
  }
  return result;
}

uint32_t ui_backend_select_font(uint32_t dc, uint32_t font, uint32_t *previous) {
  ++selectFontAttempts;
  if (failSelectFontAttempts.erase(selectFontAttempts))
    return UI_STATUS_OUT_OF_MEMORY;
  uint32_t result = status(Operation::SelectFont);
  if (result != UI_STATUS_OK) return result;
  ++selectFontCalls;
  const auto current = dcFonts.find(dc);
  const auto currentFormat = dcFontFormats.find(dc);
  if (currentFormat != dcFontFormats.end()) {
    *previous = nextFont++;
    fontFormats.emplace(*previous, currentFormat->second);
  } else if (current != dcFonts.end() &&
             fontFormats.find(current->second) != fontFormats.end()) {
    *previous = nextFont++;
    fontFormats.emplace(*previous, fontFormats.at(current->second));
  } else if (current != dcFonts.end()) {
    *previous = returnedPreviousFont;
  } else {
    *previous = UNDOS_FONT_NONE;
  }
  const auto currentDescriptor = dcFontDescriptors.find(dc);
  if (*previous != UNDOS_FONT_NONE && currentDescriptor != dcFontDescriptors.end()) {
    fontDescriptors[*previous] = currentDescriptor->second;
    ++fontReferences[*previous];
  }
  selectedToken = font;
  selectedTokenValid = true;
  dcFonts[dc] = font;
  const auto targetFormat = fontFormats.find(font);
  if (targetFormat != fontFormats.end())
    dcFontFormats[dc] = targetFormat->second;
  else
    dcFontFormats.erase(dc);
  const auto targetDescriptor = fontDescriptors.find(font);
  if (targetDescriptor != fontDescriptors.end())
    dcFontDescriptors[dc] = targetDescriptor->second;
  else
    dcFontDescriptors.erase(dc);
  return UI_STATUS_OK;
}

uint32_t ui_backend_set_font_text_format(uint32_t font, uint32_t style,
                                         uint32_t layout,
                                         uint32_t repertoire) {
  const uint32_t result = status(Operation::SetFontTextFormat);
  if (result != UI_STATUS_OK) return result;
  ++setTextFormatCalls;
  lastTextStyle = style;
  lastTextLayout = layout;
  lastTextRepertoire = repertoire;
  fontFormats[font] = {style, layout, repertoire};
  for (const auto &selected : dcFonts)
    if (selected.second == font)
      dcFontFormats[selected.first] = fontFormats[font];
  return UI_STATUS_OK;
}

uint32_t ui_backend_get_font_metrics(uint32_t font, UiTextMetrics *metrics) {
  const uint32_t result = status(Operation::GetFontMetrics);
  if (result != UI_STATUS_OK) return result;
  const auto descriptor = fontDescriptors.find(font);
  const uint32_t generation = descriptor == fontDescriptors.end()
      ? 9 : descriptor->second.generation;
  *metrics = {generation, 12, 4, 0, 16, 12, 8, 16, 0, 0, 8, 16};
  return UI_STATUS_OK;
}

uint32_t ui_backend_measure_text(uint32_t font, const char *text,
                                 UiTextExtent *extent) {
  ++fontMeasureCalls;
  uint32_t result = status(Operation::MeasureText);
  if (result != UI_STATUS_OK) return result;
  uint32_t width = 42;
  if (variableTextMetrics) {
    width = 0;
    const uint32_t layout = fontFormats[font].layout;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text);
         *p;) {
      if (layout == UNDOS_TEXT_UNIFORM_GRID) {
        width += 8;
        p += *p < 0x80 ? 1 :
             (*p & 0xE0) == 0xC0 ? 2 :
             (*p & 0xF0) == 0xE0 ? 3 : 4;
      } else if (*p < 0x80) {
        width += *p == 'i' ? 3u : *p == 'W' ? 10u : *p == '.' ? 4u : 7u;
        ++p;
      } else {
        width += 8;
        p += (*p & 0xE0) == 0xC0 ? 2 :
             (*p & 0xF0) == 0xE0 ? 3 : 4;
      }
    }
  }
  const auto descriptor = fontDescriptors.find(font);
  const uint32_t generation = descriptor == fontDescriptors.end()
      ? 9 : descriptor->second.generation;
  if (changedFontTextIsWider && generation != 9) width *= 2;
  *extent = {generation, width, 16, 12, 0, 0,
             static_cast<int32_t>(width), 16};
  return UI_STATUS_OK;
}

uint32_t ui_backend_draw_text(uint32_t dc, int32_t x, int32_t y,
                              const char *text) {
  uint32_t result = status(Operation::DrawText);
  if (result == UI_STATUS_OK) {
    gdiOps.push_back({4, x, y, 0, 0, static_cast<int32_t>(lastForeground)});
    ++drawCalls;
    drawnStrings.emplace_back(text);
    const auto selected = dcFonts.find(dc);
    drawnFontLayouts.push_back(
        selected == dcFonts.end() ? UNDOS_TEXT_PROPORTIONAL
                                  : fontFormats[selected->second].layout);
    const auto descriptor = selected == dcFonts.end()
        ? fontDescriptors.end() : fontDescriptors.find(selected->second);
    drawnFontGenerations.push_back(descriptor == fontDescriptors.end()
        ? UINT32_MAX : descriptor->second.generation);
  }
  return result;
}
}

