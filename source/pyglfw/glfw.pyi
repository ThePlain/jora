"""jora.glfw: GLFW 3.4. Handles are objects (Window, Monitor, Cursor); everything that belongs to no
handle is a module function, factories included (create_window, get_monitors, create_cursor, ...).

GLFW errors raise Error (its GLFW code in .code). Callbacks run inside GLFW calls (poll_events,
wait_events, set_size, ...); an exception a callback raises is raised by that call. GLFW wants
most calls on the main thread. GL itself: window.make_context_current(), then
jora.gl.load(LOADER)."""

from collections.abc import Buffer, Callable, Iterable, Sequence
from typing import Any, Final, NamedTuple, final

from jora.math import f32vec2, i32rect, i32vec2, i32vec4

_Image = tuple[int, int, Buffer]          # (width, height, RGBA8 pixels)

class Error(RuntimeError):
    code: int

class VideoMode(NamedTuple):
    width: int
    height: int
    red_bits: int
    green_bits: int
    blue_bits: int
    refresh_rate: int

LOADER: Final[object]
"""A capsule of glfwGetProcAddress for jora.gl.load()."""

# initialization, version, errors ------------------------------------------------------------------

def init() -> None: ...
def terminate() -> None:
    """Every Window, Cursor and Monitor object loses its handle: GLFW destroys them."""
def init_hint(hint: int, value: int, /) -> None: ...
def get_version() -> tuple[int, int, int]: ...
def get_version_string() -> str: ...
def get_error() -> tuple[int, str] | None:
    """An error GLFW reported that no call raised yet; mostly None, calls raise their errors."""
def get_platform() -> int: ...
def platform_supported(platform: int, /) -> bool: ...

# events, input, time, clipboard -----------------------------------------------------------------

def poll_events() -> None: ...
def wait_events(timeout: float | None = None, /) -> None: ...
def wait_events_timeout(timeout: float, /) -> None: ...
def post_empty_event() -> None: ...
def raw_mouse_motion_supported() -> bool: ...
def get_key_name(key: int, scancode: int = 0, /) -> str | None: ...
def get_key_scancode(key: int, /) -> int: ...
def get_clipboard_string() -> str | None: ...
def set_clipboard_string(text: str, /) -> None: ...
def get_time() -> float: ...
def set_time(seconds: float, /) -> None: ...
def get_timer_value() -> int: ...
def get_timer_frequency() -> int: ...

# context ----------------------------------------------------------------------------------------

def get_current_context() -> Window | None: ...
def swap_interval(interval: int, /) -> None: ...
def extension_supported(name: str, /) -> bool: ...
def get_proc_address(name: str, /) -> int: ...

# windows ----------------------------------------------------------------------------------------

def default_window_hints() -> None: ...
def window_hint(hint: int, value: int, /) -> None: ...
def window_hint_string(hint: int, value: str, /) -> None: ...
def create_window(width: int, height: int, title: str, monitor: Monitor | None = None,
                  share: Window | None = None) -> Window: ...

@final
class Window:
    """A GLFW window and its context. destroy() or the object's end destroys it."""
    should_close: bool
    title: str
    @property
    def pos(self) -> i32vec2: ...
    @pos.setter
    def pos(self, value: i32vec2 | Sequence[int], /) -> None: ...
    @property
    def size(self) -> i32vec2: ...
    @size.setter
    def size(self, value: i32vec2 | Sequence[int], /) -> None: ...
    @property
    def framebuffer_size(self) -> i32vec2: ...
    @property
    def frame_size(self) -> i32vec4:
        """left, top, right, bottom"""
    @property
    def content_scale(self) -> f32vec2: ...
    opacity: float
    @property
    def monitor(self) -> Monitor | None: ...
    @property
    def cursor_pos(self) -> f32vec2: ...
    @cursor_pos.setter
    def cursor_pos(self, value: f32vec2 | Sequence[float], /) -> None: ...

    pos_callback: Callable[[Window, int, int], Any] | None
    size_callback: Callable[[Window, int, int], Any] | None
    close_callback: Callable[[Window], Any] | None
    refresh_callback: Callable[[Window], Any] | None
    focus_callback: Callable[[Window, bool], Any] | None
    iconify_callback: Callable[[Window, bool], Any] | None
    maximize_callback: Callable[[Window, bool], Any] | None
    framebuffer_size_callback: Callable[[Window, int, int], Any] | None
    content_scale_callback: Callable[[Window, float, float], Any] | None
    key_callback: Callable[[Window, int, int, int, int], Any] | None
    """(window, key, scancode, action, mods)"""
    char_callback: Callable[[Window, str], Any] | None
    """(window, the character as a one-character str)"""
    mouse_button_callback: Callable[[Window, int, int, int], Any] | None
    """(window, button, action, mods)"""
    cursor_pos_callback: Callable[[Window, float, float], Any] | None
    cursor_enter_callback: Callable[[Window, bool], Any] | None
    scroll_callback: Callable[[Window, float, float], Any] | None
    drop_callback: Callable[[Window, list[str]], Any] | None

    def destroy(self) -> None: ...
    def make_context_current(self) -> None: ...
    def swap_buffers(self) -> None: ...
    def iconify(self) -> None: ...
    def restore(self) -> None: ...
    def maximize(self) -> None: ...
    def show(self) -> None: ...
    def hide(self) -> None: ...
    def focus(self) -> None: ...
    def request_attention(self) -> None: ...
    def set_icon(self, images: Iterable[_Image] | None, /) -> None: ...
    def set_size_limits(self, min_width: int, min_height: int, max_width: int, max_height: int, /) -> None: ...
    def set_aspect_ratio(self, numerator: int, denominator: int, /) -> None: ...
    def set_monitor(self, monitor: Monitor | None, xpos: int, ypos: int, width: int, height: int,
                    refresh_rate: int, /) -> None: ...
    def get_attrib(self, attrib: int, /) -> int: ...
    def set_attrib(self, attrib: int, value: int, /) -> None: ...
    def get_input_mode(self, mode: int, /) -> int: ...
    def set_input_mode(self, mode: int, value: int, /) -> None: ...
    def get_key(self, key: int, /) -> int: ...
    def get_mouse_button(self, button: int, /) -> int: ...
    def set_cursor(self, cursor: Cursor | None, /) -> None: ...

# monitors ---------------------------------------------------------------------------------------

def get_monitors() -> tuple[Monitor, ...]: ...
def get_primary_monitor() -> Monitor | None: ...
def set_monitor_callback(callback: Callable[[Monitor, int], Any] | None, /) -> Callable[[Monitor, int], Any] | None:
    """(monitor, CONNECTED | DISCONNECTED); returns the previous callback."""

@final
class Monitor:
    """One object per monitor, while it is connected."""
    @property
    def connected(self) -> bool: ...
    @property
    def name(self) -> str: ...
    @property
    def pos(self) -> i32vec2: ...
    @property
    def workarea(self) -> i32rect: ...
    @property
    def physical_size(self) -> i32vec2:
        """millimetres"""
    @property
    def content_scale(self) -> f32vec2: ...
    @property
    def video_mode(self) -> VideoMode | None: ...
    @property
    def video_modes(self) -> tuple[VideoMode, ...]: ...
    @property
    def gamma_ramp(self) -> tuple[tuple[int, ...], tuple[int, ...], tuple[int, ...]] | None: ...
    @gamma_ramp.setter
    def gamma_ramp(self, value: Sequence[Sequence[int]], /) -> None: ...
    def set_gamma(self, gamma: float, /) -> None: ...

# cursors ----------------------------------------------------------------------------------------

def create_cursor(image: _Image, xhot: int = 0, yhot: int = 0, /) -> Cursor: ...
def create_standard_cursor(shape: int, /) -> Cursor: ...

@final
class Cursor:
    def destroy(self) -> None: ...

# joysticks and gamepads -------------------------------------------------------------------------

def joystick_present(jid: int, /) -> bool: ...
def joystick_is_gamepad(jid: int, /) -> bool: ...
def get_joystick_axes(jid: int, /) -> tuple[float, ...] | None: ...
def get_joystick_buttons(jid: int, /) -> tuple[int, ...] | None: ...
def get_joystick_hats(jid: int, /) -> tuple[int, ...] | None: ...
def get_joystick_name(jid: int, /) -> str | None: ...
def get_joystick_guid(jid: int, /) -> str | None: ...
def get_gamepad_name(jid: int, /) -> str | None: ...
def get_gamepad_state(jid: int, /) -> tuple[tuple[int, ...], tuple[float, ...]] | None:
    """(15 buttons, 6 axes), or None when the joystick is no gamepad."""
def update_gamepad_mappings(mappings: str, /) -> bool: ...
def set_joystick_callback(callback: Callable[[int, int], Any] | None, /) -> Callable[[int, int], Any] | None:
    """(jid, CONNECTED | DISCONNECTED); returns the previous callback."""

# constants: every GLFW_* of glfw3.h, GLFW_ dropped -------------------------------------------------

VERSION_MAJOR: Final[int]
VERSION_MINOR: Final[int]
VERSION_REVISION: Final[int]
TRUE: Final[int]
FALSE: Final[int]
RELEASE: Final[int]
PRESS: Final[int]
REPEAT: Final[int]
HAT_CENTERED: Final[int]
HAT_UP: Final[int]
HAT_RIGHT: Final[int]
HAT_DOWN: Final[int]
HAT_LEFT: Final[int]
HAT_RIGHT_UP: Final[int]
HAT_RIGHT_DOWN: Final[int]
HAT_LEFT_UP: Final[int]
HAT_LEFT_DOWN: Final[int]
KEY_UNKNOWN: Final[int]
KEY_SPACE: Final[int]
KEY_APOSTROPHE: Final[int]
KEY_COMMA: Final[int]
KEY_MINUS: Final[int]
KEY_PERIOD: Final[int]
KEY_SLASH: Final[int]
KEY_0: Final[int]
KEY_1: Final[int]
KEY_2: Final[int]
KEY_3: Final[int]
KEY_4: Final[int]
KEY_5: Final[int]
KEY_6: Final[int]
KEY_7: Final[int]
KEY_8: Final[int]
KEY_9: Final[int]
KEY_SEMICOLON: Final[int]
KEY_EQUAL: Final[int]
KEY_A: Final[int]
KEY_B: Final[int]
KEY_C: Final[int]
KEY_D: Final[int]
KEY_E: Final[int]
KEY_F: Final[int]
KEY_G: Final[int]
KEY_H: Final[int]
KEY_I: Final[int]
KEY_J: Final[int]
KEY_K: Final[int]
KEY_L: Final[int]
KEY_M: Final[int]
KEY_N: Final[int]
KEY_O: Final[int]
KEY_P: Final[int]
KEY_Q: Final[int]
KEY_R: Final[int]
KEY_S: Final[int]
KEY_T: Final[int]
KEY_U: Final[int]
KEY_V: Final[int]
KEY_W: Final[int]
KEY_X: Final[int]
KEY_Y: Final[int]
KEY_Z: Final[int]
KEY_LEFT_BRACKET: Final[int]
KEY_BACKSLASH: Final[int]
KEY_RIGHT_BRACKET: Final[int]
KEY_GRAVE_ACCENT: Final[int]
KEY_WORLD_1: Final[int]
KEY_WORLD_2: Final[int]
KEY_ESCAPE: Final[int]
KEY_ENTER: Final[int]
KEY_TAB: Final[int]
KEY_BACKSPACE: Final[int]
KEY_INSERT: Final[int]
KEY_DELETE: Final[int]
KEY_RIGHT: Final[int]
KEY_LEFT: Final[int]
KEY_DOWN: Final[int]
KEY_UP: Final[int]
KEY_PAGE_UP: Final[int]
KEY_PAGE_DOWN: Final[int]
KEY_HOME: Final[int]
KEY_END: Final[int]
KEY_CAPS_LOCK: Final[int]
KEY_SCROLL_LOCK: Final[int]
KEY_NUM_LOCK: Final[int]
KEY_PRINT_SCREEN: Final[int]
KEY_PAUSE: Final[int]
KEY_F1: Final[int]
KEY_F2: Final[int]
KEY_F3: Final[int]
KEY_F4: Final[int]
KEY_F5: Final[int]
KEY_F6: Final[int]
KEY_F7: Final[int]
KEY_F8: Final[int]
KEY_F9: Final[int]
KEY_F10: Final[int]
KEY_F11: Final[int]
KEY_F12: Final[int]
KEY_F13: Final[int]
KEY_F14: Final[int]
KEY_F15: Final[int]
KEY_F16: Final[int]
KEY_F17: Final[int]
KEY_F18: Final[int]
KEY_F19: Final[int]
KEY_F20: Final[int]
KEY_F21: Final[int]
KEY_F22: Final[int]
KEY_F23: Final[int]
KEY_F24: Final[int]
KEY_F25: Final[int]
KEY_KP_0: Final[int]
KEY_KP_1: Final[int]
KEY_KP_2: Final[int]
KEY_KP_3: Final[int]
KEY_KP_4: Final[int]
KEY_KP_5: Final[int]
KEY_KP_6: Final[int]
KEY_KP_7: Final[int]
KEY_KP_8: Final[int]
KEY_KP_9: Final[int]
KEY_KP_DECIMAL: Final[int]
KEY_KP_DIVIDE: Final[int]
KEY_KP_MULTIPLY: Final[int]
KEY_KP_SUBTRACT: Final[int]
KEY_KP_ADD: Final[int]
KEY_KP_ENTER: Final[int]
KEY_KP_EQUAL: Final[int]
KEY_LEFT_SHIFT: Final[int]
KEY_LEFT_CONTROL: Final[int]
KEY_LEFT_ALT: Final[int]
KEY_LEFT_SUPER: Final[int]
KEY_RIGHT_SHIFT: Final[int]
KEY_RIGHT_CONTROL: Final[int]
KEY_RIGHT_ALT: Final[int]
KEY_RIGHT_SUPER: Final[int]
KEY_MENU: Final[int]
KEY_LAST: Final[int]
MOD_SHIFT: Final[int]
MOD_CONTROL: Final[int]
MOD_ALT: Final[int]
MOD_SUPER: Final[int]
MOD_CAPS_LOCK: Final[int]
MOD_NUM_LOCK: Final[int]
MOUSE_BUTTON_1: Final[int]
MOUSE_BUTTON_2: Final[int]
MOUSE_BUTTON_3: Final[int]
MOUSE_BUTTON_4: Final[int]
MOUSE_BUTTON_5: Final[int]
MOUSE_BUTTON_6: Final[int]
MOUSE_BUTTON_7: Final[int]
MOUSE_BUTTON_8: Final[int]
MOUSE_BUTTON_LAST: Final[int]
MOUSE_BUTTON_LEFT: Final[int]
MOUSE_BUTTON_RIGHT: Final[int]
MOUSE_BUTTON_MIDDLE: Final[int]
JOYSTICK_1: Final[int]
JOYSTICK_2: Final[int]
JOYSTICK_3: Final[int]
JOYSTICK_4: Final[int]
JOYSTICK_5: Final[int]
JOYSTICK_6: Final[int]
JOYSTICK_7: Final[int]
JOYSTICK_8: Final[int]
JOYSTICK_9: Final[int]
JOYSTICK_10: Final[int]
JOYSTICK_11: Final[int]
JOYSTICK_12: Final[int]
JOYSTICK_13: Final[int]
JOYSTICK_14: Final[int]
JOYSTICK_15: Final[int]
JOYSTICK_16: Final[int]
JOYSTICK_LAST: Final[int]
GAMEPAD_BUTTON_A: Final[int]
GAMEPAD_BUTTON_B: Final[int]
GAMEPAD_BUTTON_X: Final[int]
GAMEPAD_BUTTON_Y: Final[int]
GAMEPAD_BUTTON_LEFT_BUMPER: Final[int]
GAMEPAD_BUTTON_RIGHT_BUMPER: Final[int]
GAMEPAD_BUTTON_BACK: Final[int]
GAMEPAD_BUTTON_START: Final[int]
GAMEPAD_BUTTON_GUIDE: Final[int]
GAMEPAD_BUTTON_LEFT_THUMB: Final[int]
GAMEPAD_BUTTON_RIGHT_THUMB: Final[int]
GAMEPAD_BUTTON_DPAD_UP: Final[int]
GAMEPAD_BUTTON_DPAD_RIGHT: Final[int]
GAMEPAD_BUTTON_DPAD_DOWN: Final[int]
GAMEPAD_BUTTON_DPAD_LEFT: Final[int]
GAMEPAD_BUTTON_LAST: Final[int]
GAMEPAD_BUTTON_CROSS: Final[int]
GAMEPAD_BUTTON_CIRCLE: Final[int]
GAMEPAD_BUTTON_SQUARE: Final[int]
GAMEPAD_BUTTON_TRIANGLE: Final[int]
GAMEPAD_AXIS_LEFT_X: Final[int]
GAMEPAD_AXIS_LEFT_Y: Final[int]
GAMEPAD_AXIS_RIGHT_X: Final[int]
GAMEPAD_AXIS_RIGHT_Y: Final[int]
GAMEPAD_AXIS_LEFT_TRIGGER: Final[int]
GAMEPAD_AXIS_RIGHT_TRIGGER: Final[int]
GAMEPAD_AXIS_LAST: Final[int]
NO_ERROR: Final[int]
NOT_INITIALIZED: Final[int]
NO_CURRENT_CONTEXT: Final[int]
INVALID_ENUM: Final[int]
INVALID_VALUE: Final[int]
OUT_OF_MEMORY: Final[int]
API_UNAVAILABLE: Final[int]
VERSION_UNAVAILABLE: Final[int]
PLATFORM_ERROR: Final[int]
FORMAT_UNAVAILABLE: Final[int]
NO_WINDOW_CONTEXT: Final[int]
CURSOR_UNAVAILABLE: Final[int]
FEATURE_UNAVAILABLE: Final[int]
FEATURE_UNIMPLEMENTED: Final[int]
PLATFORM_UNAVAILABLE: Final[int]
FOCUSED: Final[int]
ICONIFIED: Final[int]
RESIZABLE: Final[int]
VISIBLE: Final[int]
DECORATED: Final[int]
AUTO_ICONIFY: Final[int]
FLOATING: Final[int]
MAXIMIZED: Final[int]
CENTER_CURSOR: Final[int]
TRANSPARENT_FRAMEBUFFER: Final[int]
HOVERED: Final[int]
FOCUS_ON_SHOW: Final[int]
MOUSE_PASSTHROUGH: Final[int]
POSITION_X: Final[int]
POSITION_Y: Final[int]
RED_BITS: Final[int]
GREEN_BITS: Final[int]
BLUE_BITS: Final[int]
ALPHA_BITS: Final[int]
DEPTH_BITS: Final[int]
STENCIL_BITS: Final[int]
ACCUM_RED_BITS: Final[int]
ACCUM_GREEN_BITS: Final[int]
ACCUM_BLUE_BITS: Final[int]
ACCUM_ALPHA_BITS: Final[int]
AUX_BUFFERS: Final[int]
STEREO: Final[int]
SAMPLES: Final[int]
SRGB_CAPABLE: Final[int]
REFRESH_RATE: Final[int]
DOUBLEBUFFER: Final[int]
CLIENT_API: Final[int]
CONTEXT_VERSION_MAJOR: Final[int]
CONTEXT_VERSION_MINOR: Final[int]
CONTEXT_REVISION: Final[int]
CONTEXT_ROBUSTNESS: Final[int]
OPENGL_FORWARD_COMPAT: Final[int]
CONTEXT_DEBUG: Final[int]
OPENGL_DEBUG_CONTEXT: Final[int]
OPENGL_PROFILE: Final[int]
CONTEXT_RELEASE_BEHAVIOR: Final[int]
CONTEXT_NO_ERROR: Final[int]
CONTEXT_CREATION_API: Final[int]
SCALE_TO_MONITOR: Final[int]
SCALE_FRAMEBUFFER: Final[int]
COCOA_RETINA_FRAMEBUFFER: Final[int]
COCOA_FRAME_NAME: Final[int]
COCOA_GRAPHICS_SWITCHING: Final[int]
X11_CLASS_NAME: Final[int]
X11_INSTANCE_NAME: Final[int]
WIN32_KEYBOARD_MENU: Final[int]
WIN32_SHOWDEFAULT: Final[int]
WAYLAND_APP_ID: Final[int]
NO_API: Final[int]
OPENGL_API: Final[int]
OPENGL_ES_API: Final[int]
NO_ROBUSTNESS: Final[int]
NO_RESET_NOTIFICATION: Final[int]
LOSE_CONTEXT_ON_RESET: Final[int]
OPENGL_ANY_PROFILE: Final[int]
OPENGL_CORE_PROFILE: Final[int]
OPENGL_COMPAT_PROFILE: Final[int]
CURSOR: Final[int]
STICKY_KEYS: Final[int]
STICKY_MOUSE_BUTTONS: Final[int]
LOCK_KEY_MODS: Final[int]
RAW_MOUSE_MOTION: Final[int]
CURSOR_NORMAL: Final[int]
CURSOR_HIDDEN: Final[int]
CURSOR_DISABLED: Final[int]
CURSOR_CAPTURED: Final[int]
ANY_RELEASE_BEHAVIOR: Final[int]
RELEASE_BEHAVIOR_FLUSH: Final[int]
RELEASE_BEHAVIOR_NONE: Final[int]
NATIVE_CONTEXT_API: Final[int]
EGL_CONTEXT_API: Final[int]
OSMESA_CONTEXT_API: Final[int]
ANGLE_PLATFORM_TYPE_NONE: Final[int]
ANGLE_PLATFORM_TYPE_OPENGL: Final[int]
ANGLE_PLATFORM_TYPE_OPENGLES: Final[int]
ANGLE_PLATFORM_TYPE_D3D9: Final[int]
ANGLE_PLATFORM_TYPE_D3D11: Final[int]
ANGLE_PLATFORM_TYPE_VULKAN: Final[int]
ANGLE_PLATFORM_TYPE_METAL: Final[int]
WAYLAND_PREFER_LIBDECOR: Final[int]
WAYLAND_DISABLE_LIBDECOR: Final[int]
ANY_POSITION: Final[int]
ARROW_CURSOR: Final[int]
IBEAM_CURSOR: Final[int]
CROSSHAIR_CURSOR: Final[int]
POINTING_HAND_CURSOR: Final[int]
RESIZE_EW_CURSOR: Final[int]
RESIZE_NS_CURSOR: Final[int]
RESIZE_NWSE_CURSOR: Final[int]
RESIZE_NESW_CURSOR: Final[int]
RESIZE_ALL_CURSOR: Final[int]
NOT_ALLOWED_CURSOR: Final[int]
HRESIZE_CURSOR: Final[int]
VRESIZE_CURSOR: Final[int]
HAND_CURSOR: Final[int]
CONNECTED: Final[int]
DISCONNECTED: Final[int]
JOYSTICK_HAT_BUTTONS: Final[int]
ANGLE_PLATFORM_TYPE: Final[int]
PLATFORM: Final[int]
COCOA_CHDIR_RESOURCES: Final[int]
COCOA_MENUBAR: Final[int]
X11_XCB_VULKAN_SURFACE: Final[int]
WAYLAND_LIBDECOR: Final[int]
ANY_PLATFORM: Final[int]
PLATFORM_WIN32: Final[int]
PLATFORM_COCOA: Final[int]
PLATFORM_WAYLAND: Final[int]
PLATFORM_X11: Final[int]
PLATFORM_NULL: Final[int]
DONT_CARE: Final[int]
