"""jora.glfw on the real desktop: hidden windows, the monitors there are, no input devices needed."""

from __future__ import annotations

import gc
import os
import sys

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "bin"))

from jora import gl, glfw  # noqa: E402
from jora.math import f32vec2, i32rect, i32vec2, i32vec4  # noqa: E402


@pytest.fixture
def ready():
    glfw.init()
    glfw.default_window_hints()
    glfw.window_hint(glfw.VISIBLE, glfw.FALSE)
    yield
    gc.collect()
    glfw.terminate()


@pytest.fixture
def window(ready):
    glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR, 4)
    glfw.window_hint(glfw.CONTEXT_VERSION_MINOR, 5)
    glfw.window_hint(glfw.OPENGL_PROFILE, glfw.OPENGL_CORE_PROFILE)
    w = glfw.create_window(320, 200, "jora.glfw test")
    yield w
    w.destroy()


# module -----------------------------------------------------------------------------------------

def test_version_constants_and_types():
    assert glfw.get_version() >= (3, 4, 0) and glfw.get_version_string().startswith("3.4")
    assert (glfw.KEY_W, glfw.PRESS, glfw.RELEASE, glfw.DONT_CARE) == (87, 1, 0, -1)
    assert glfw.HAT_RIGHT_UP == glfw.HAT_RIGHT | glfw.HAT_UP and glfw.KEY_LAST == glfw.KEY_MENU
    for cls in (glfw.Window, glfw.Monitor, glfw.Cursor):
        with pytest.raises(TypeError):
            cls()
    assert issubclass(glfw.Error, RuntimeError) and type(glfw.LOADER).__name__ == "PyCapsule"


def test_calls_before_init_raise_glfw_errors():
    with pytest.raises(glfw.Error) as raised:
        glfw.get_monitors()
    assert raised.value.code == glfw.NOT_INITIALIZED and glfw.get_error() is None


def test_errors_carry_their_code(ready):
    with pytest.raises(glfw.Error, match="Invalid window hint") as raised:
        glfw.window_hint(0x12345, 1)
    assert raised.value.code == glfw.INVALID_ENUM
    with pytest.raises(TypeError):
        glfw.window_hint("x", 1)
    assert glfw.get_platform() in (glfw.PLATFORM_WIN32, glfw.PLATFORM_X11, glfw.PLATFORM_WAYLAND, glfw.PLATFORM_COCOA)
    assert glfw.platform_supported(glfw.get_platform())


def test_time_events_and_keys(ready):
    glfw.set_time(10.0)
    assert 10.0 <= glfw.get_time() < 11.0
    assert glfw.get_timer_frequency() > 0 and glfw.get_timer_value() > 0
    glfw.post_empty_event()
    glfw.wait_events(0.05)
    glfw.wait_events_timeout(0.0)
    glfw.poll_events()
    assert isinstance(glfw.get_key_scancode(glfw.KEY_A), int)
    assert glfw.get_key_name(glfw.KEY_A, 0) in (None, "a", "A") or isinstance(glfw.get_key_name(glfw.KEY_A), str)
    assert isinstance(glfw.raw_mouse_motion_supported(), bool)


def test_the_clipboard_round_trips(window):
    import time
    for _ in range(10):                                                # the clipboard is the desktop's: another
        try:                                                           # program may hold it for a moment
            before = glfw.get_clipboard_string()
            break
        except glfw.Error as error:
            if "Failed to open clipboard" not in str(error):
                raise
            time.sleep(0.1)
    else:
        pytest.skip("another program holds the clipboard")
    try:
        glfw.set_clipboard_string("jora: ёж ✓")
        assert glfw.get_clipboard_string() == "jora: ёж ✓"
    finally:
        if before is not None:
            glfw.set_clipboard_string(before)


# monitors ---------------------------------------------------------------------------------------

def test_monitors_are_one_object_each(ready):
    monitors = glfw.get_monitors()
    if not monitors:
        pytest.skip("no monitor")
    primary = glfw.get_primary_monitor()
    assert monitors[0] is primary and glfw.get_monitors()[0] is primary
    assert primary.connected and isinstance(primary.name, str) and repr(primary) == f"Monitor({primary.name})"
    assert type(primary.pos) is i32vec2 and type(primary.workarea) is i32rect and type(primary.physical_size) is i32vec2
    assert type(primary.content_scale) is f32vec2 and primary.content_scale.x > 0
    mode = primary.video_mode
    assert isinstance(mode, glfw.VideoMode) and mode.width > 0 and mode.refresh_rate >= 0 and mode in primary.video_modes
    assert primary.workarea.w <= mode.width and primary.workarea.h <= mode.height
    ramp = primary.gamma_ramp
    if ramp is not None:
        assert len(ramp) == 3 and len(ramp[0]) == len(ramp[1]) == len(ramp[2])
    with pytest.raises(ValueError):
        primary.gamma_ramp = ((0, 1), (0,), (0, 1))                    # refused before GLFW sees it
    with pytest.raises(TypeError):
        primary.gamma_ramp = "rgb"
    previous = glfw.set_monitor_callback(lambda monitor, event: None)
    assert glfw.set_monitor_callback(previous) is not None


def test_terminate_takes_every_handle(ready):
    w = glfw.create_window(64, 64, "gone")
    cursor = glfw.create_standard_cursor(glfw.ARROW_CURSOR)
    monitor = glfw.get_primary_monitor()
    glfw.terminate()
    assert repr(w) == "Window(destroyed)" and repr(cursor) == "Cursor(destroyed)"
    with pytest.raises(RuntimeError, match="destroyed"):
        w.size
    if monitor is not None:
        assert not monitor.connected and repr(monitor) == "Monitor(disconnected)"
        with pytest.raises(RuntimeError, match="disconnected"):
            monitor.name
    glfw.init()                                                        # the fixture terminates again
    w.destroy()
    cursor.destroy()


# windows ----------------------------------------------------------------------------------------

def test_a_window_reads_and_writes_its_state(window):
    assert repr(window) == "Window('jora.glfw test')" and window.title == "jora.glfw test"
    window.title = "ёж и окно"
    assert window.title == "ёж и окно"
    assert type(window.size) is i32vec2 and tuple(window.size) == (320, 200)
    window.size = i32vec2(400, 300)
    assert tuple(window.size) == (400, 300) and type(window.framebuffer_size) is i32vec2
    window.size = (420, 310)
    assert tuple(window.size) == (420, 310)
    window.pos = (120, 140)
    assert type(window.pos) is i32vec2 and type(window.frame_size) is i32vec4 and type(window.content_scale) is f32vec2
    assert window.monitor is None and type(window.cursor_pos) is f32vec2
    window.opacity = 0.5
    assert window.opacity == pytest.approx(0.5, abs=0.01) or window.opacity == 1.0     # not every platform does it
    assert not window.should_close
    window.should_close = True
    assert window.should_close
    assert window.get_attrib(glfw.VISIBLE) == glfw.FALSE and window.get_attrib(glfw.RESIZABLE) == glfw.TRUE
    window.set_attrib(glfw.RESIZABLE, glfw.FALSE)
    assert window.get_attrib(glfw.RESIZABLE) == glfw.FALSE
    assert window.get_input_mode(glfw.CURSOR) == glfw.CURSOR_NORMAL
    window.set_input_mode(glfw.STICKY_KEYS, glfw.TRUE)
    assert window.get_input_mode(glfw.STICKY_KEYS) == glfw.TRUE
    assert window.get_key(glfw.KEY_W) == glfw.RELEASE and window.get_mouse_button(glfw.MOUSE_BUTTON_LEFT) == glfw.RELEASE
    window.set_size_limits(100, 100, glfw.DONT_CARE, glfw.DONT_CARE)
    window.set_aspect_ratio(glfw.DONT_CARE, glfw.DONT_CARE)
    with pytest.raises(glfw.Error) as raised:
        window.get_key(-5)
    assert raised.value.code == glfw.INVALID_ENUM
    with pytest.raises(TypeError):
        window.size = (1, 2, 3)
    with pytest.raises(TypeError):
        del window.title


def test_callbacks_belong_to_their_window(window):
    seen = []
    window.size_callback = lambda w, width, height: seen.append(("size", w is window, width, height))
    window.framebuffer_size_callback = lambda w, width, height: seen.append(("framebuffer", w is window))
    assert window.size_callback is not None and window.key_callback is None
    window.size = (360, 240)
    glfw.poll_events()
    assert ("size", True, 360, 240) in seen and ("framebuffer", True) in seen
    window.size_callback = None
    seen.clear()
    window.size = (300, 220)
    glfw.poll_events()
    assert not any(event[0] == "size" for event in seen)
    with pytest.raises(TypeError):
        window.key_callback = 5


def test_a_callback_exception_is_raised_by_the_call_that_ran_it(window, monkeypatch):
    unraisable = []
    monkeypatch.setattr(sys, "unraisablehook", lambda info: unraisable.append(info.exc_value))

    def size(w, width, height):
        raise ValueError(f"size {width}")

    def framebuffer(w, width, height):
        raise KeyError("framebuffer")

    window.size_callback = size
    window.framebuffer_size_callback = framebuffer
    with pytest.raises((ValueError, KeyError)) as raised:              # GLFW decides which fires first
        window.size = (333, 222)
        glfw.poll_events()
    others = [e for e in unraisable if isinstance(e, (ValueError, KeyError))]
    assert len(others) == 1 and type(others[0]) is not type(raised.value)   # the second went to the hook
    window.size_callback = window.framebuffer_size_callback = None
    glfw.poll_events()                                                 # nothing left pending


def test_a_window_in_a_cycle_with_its_callback_is_collected(ready):
    w = glfw.create_window(64, 64, "cycle")
    w.close_callback = lambda window: w.title                          # the window holds a closure holding it
    del w
    gc.collect()
    glfw.poll_events()
    assert glfw.get_current_context() is None


def test_destroyed_windows_refuse_and_destroy_twice(ready):
    w = glfw.create_window(64, 64, "x")
    w.destroy()
    w.destroy()
    assert repr(w) == "Window(destroyed)"
    with pytest.raises(RuntimeError, match="destroyed"):
        w.show()


def test_the_context_loads_jora_gl(window):
    window.make_context_current()
    assert glfw.get_current_context() is window
    assert glfw.get_proc_address("glClear") != 0 and glfw.get_proc_address("glNoSuchThing") == 0
    assert glfw.extension_supported("GL_ARB_shader_draw_parameters") in (True, False)
    glfw.swap_interval(0)
    assert gl.load(glfw.LOADER) >= (4, 5)
    gl.clear_color(0.1, 0.2, 0.3)
    gl.clear(gl.COLOR_BUFFER_BIT)
    window.swap_buffers()
    assert gl.error() == gl.NO_ERROR
    gl.unload()
    with pytest.raises((TypeError, ValueError)):
        gl.load(object())


# cursors and icons ------------------------------------------------------------------------------

def test_cursors_and_icons(window):
    arrow = glfw.create_standard_cursor(glfw.HAND_CURSOR)
    pixels = bytes([255, 0, 0, 255]) * 16
    custom = glfw.create_cursor((4, 4, pixels), 1, 2)
    window.set_cursor(arrow)
    window.set_cursor(custom)
    del custom
    gc.collect()                                                       # the window keeps it alive
    window.set_cursor(None)
    window.set_icon([(4, 4, pixels), (2, 2, memoryview(pixels)[:16])])
    window.set_icon(None)
    arrow.destroy()
    arrow.destroy()
    assert repr(arrow) == "Cursor(destroyed)"
    with pytest.raises(ValueError, match="4x4 RGBA8"):
        glfw.create_cursor((4, 4, b"short"))
    with pytest.raises(TypeError):
        glfw.create_cursor((4, 4))
    with pytest.raises(RuntimeError):
        window.set_cursor(arrow)


# joysticks --------------------------------------------------------------------------------------

def test_absent_joysticks_answer_none(ready):
    jid = glfw.JOYSTICK_LAST
    if glfw.joystick_present(jid):
        pytest.skip("a joystick is plugged into the last slot")
    assert not glfw.joystick_is_gamepad(jid)
    assert glfw.get_joystick_axes(jid) is None and glfw.get_joystick_buttons(jid) is None
    assert glfw.get_joystick_hats(jid) is None and glfw.get_joystick_name(jid) is None
    assert glfw.get_joystick_guid(jid) is None and glfw.get_gamepad_name(jid) is None
    assert glfw.get_gamepad_state(jid) is None
    previous = glfw.set_joystick_callback(lambda j, event: None)
    assert glfw.set_joystick_callback(previous) is not None
    with pytest.raises(glfw.Error):
        glfw.joystick_present(99)
