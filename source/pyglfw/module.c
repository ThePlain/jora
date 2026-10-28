#include <constants.h>
#include <cursor.h>
#include <monitor.h>
#include <window.h>

// GLFW calls belong on the main thread; jora.glfw takes no locks of its own. Waiting calls
// (wait_events*, poll_events, swap_buffers) release the GIL; callbacks take it back.

#define PYGLFW_FAST (PyCFunction)(void (*)(void))

#define JORA_LOADER_CAPSULE "jora.loader"

void pyglfw_JoystickInstall(void);

static PyObject* pyglfw_Init(PyObject* module, PyObject* unused) {
    int ok = 0;
    Py_BEGIN_ALLOW_THREADS
    ok = glfwInit();
    Py_END_ALLOW_THREADS
    if (pyglfw_Check() < 0)
        return NULL;
    if (!ok) {
        PyErr_SetString(pyglfw_Error, "unable to initialize GLFW");
        return NULL;
    }
    pyglfwMonitor_Install();
    pyglfw_JoystickInstall();
    Py_RETURN_NONE;
}

// Every window, cursor and monitor object loses its handle: GLFW destroys them all.
static PyObject* pyglfw_Terminate(PyObject* module, PyObject* unused) {
    pyglfwMonitor_Forget();
    pyglfwWindow_Forget();
    pyglfwCursor_Forget();
    Py_BEGIN_ALLOW_THREADS                                  // callbacks take the GIL back
    glfwTerminate();
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

static PyObject* pyglfw_InitHint(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int hint = 0, value = 0;
    if (jora_Positional("init_hint", nargs, 2, 2) < 0 || jora_Int(args[0], &hint) < 0 || jora_Int(args[1], &value) < 0)
        return NULL;
    glfwInitHint(hint, value);
    return pyglfw_Done();
}

static PyObject* pyglfw_GetVersion(PyObject* module, PyObject* unused) {
    int major = 0, minor = 0, revision = 0;
    glfwGetVersion(&major, &minor, &revision);
    return Py_BuildValue("(iii)", major, minor, revision);
}

static PyObject* pyglfw_GetVersionString(PyObject* module, PyObject* unused) {
    return PyUnicode_FromString(glfwGetVersionString());
}

static PyObject* pyglfw_GetPlatform(PyObject* module, PyObject* unused) {
    int platform = glfwGetPlatform();
    return pyglfw_Check() < 0 ? NULL : PyLong_FromLong(platform);
}

static PyObject* pyglfw_PlatformSupported(PyObject* module, PyObject* argument) {
    int platform = 0;
    if (jora_Int(argument, &platform) < 0)
        return NULL;
    return PyBool_FromLong(glfwPlatformSupported(platform));
}

static PyObject* pyglfw_PollEvents(PyObject* module, PyObject* unused) {
    Py_BEGIN_ALLOW_THREADS
    glfwPollEvents();
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

// wait_events(timeout=None): until an event, or `timeout` seconds.
static PyObject* pyglfw_WaitEvents(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    double timeout = -1.0;
    if (jora_Positional("wait_events", nargs, 0, 1) < 0 || (nargs && args[0] != Py_None && jora_Double(args[0], &timeout) < 0))
        return NULL;
    Py_BEGIN_ALLOW_THREADS
    if (timeout < 0.0)
        glfwWaitEvents();
    else
        glfwWaitEventsTimeout(timeout);
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

static PyObject* pyglfw_WaitEventsTimeout(PyObject* module, PyObject* argument) {
    double timeout = 0.0;
    if (jora_Double(argument, &timeout) < 0)
        return NULL;
    Py_BEGIN_ALLOW_THREADS
    glfwWaitEventsTimeout(timeout);
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

static PyObject* pyglfw_PostEmptyEvent(PyObject* module, PyObject* unused) {
    glfwPostEmptyEvent();
    return pyglfw_Done();
}

static PyObject* pyglfw_RawMouseMotionSupported(PyObject* module, PyObject* unused) {
    int supported = glfwRawMouseMotionSupported();
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(supported);
}

static PyObject* pyglfw_GetKeyName(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int key = 0, scancode = 0;
    if (jora_Positional("get_key_name", nargs, 1, 2) < 0 || jora_Int(args[0], &key) < 0 || (nargs > 1 && jora_Int(args[1], &scancode) < 0))
        return NULL;
    const char* name = glfwGetKeyName(key, scancode);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!name)
        Py_RETURN_NONE;
    return PyUnicode_FromString(name);
}

static PyObject* pyglfw_GetKeyScancode(PyObject* module, PyObject* argument) {
    int key = 0;
    if (jora_Int(argument, &key) < 0)
        return NULL;
    int scancode = glfwGetKeyScancode(key);
    return pyglfw_Check() < 0 ? NULL : PyLong_FromLong(scancode);
}

static PyObject* pyglfw_GetClipboardString(PyObject* module, PyObject* unused) {
    const char* text = glfwGetClipboardString(NULL);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!text)
        Py_RETURN_NONE;
    return PyUnicode_FromString(text);
}

static PyObject* pyglfw_SetClipboardString(PyObject* module, PyObject* argument) {
    const char* text = PyUnicode_AsUTF8AndSize(argument, NULL);
    if (!text)
        return NULL;
    glfwSetClipboardString(NULL, text);
    return pyglfw_Done();
}

static PyObject* pyglfw_GetTime(PyObject* module, PyObject* unused) {
    double now = glfwGetTime();
    return pyglfw_Check() < 0 ? NULL : PyFloat_FromDouble(now);
}

static PyObject* pyglfw_SetTime(PyObject* module, PyObject* argument) {
    double now = 0.0;
    if (jora_Double(argument, &now) < 0)
        return NULL;
    glfwSetTime(now);
    return pyglfw_Done();
}

static PyObject* pyglfw_GetTimerValue(PyObject* module, PyObject* unused) {
    uint64_t value = glfwGetTimerValue();
    return pyglfw_Check() < 0 ? NULL : PyLong_FromUnsignedLongLong(value);
}

static PyObject* pyglfw_GetTimerFrequency(PyObject* module, PyObject* unused) {
    uint64_t frequency = glfwGetTimerFrequency();
    return pyglfw_Check() < 0 ? NULL : PyLong_FromUnsignedLongLong(frequency);
}

static PyObject* pyglfw_SwapInterval(PyObject* module, PyObject* argument) {
    int interval = 0;
    if (jora_Int(argument, &interval) < 0)
        return NULL;
    glfwSwapInterval(interval);
    return pyglfw_Done();
}

static PyObject* pyglfw_ExtensionSupported(PyObject* module, PyObject* argument) {
    const char* name = PyUnicode_AsUTF8AndSize(argument, NULL);
    if (!name)
        return NULL;
    int supported = glfwExtensionSupported(name);
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(supported);
}

// The address of a GL function of the current context, as an int (0 when there is none).
static PyObject* pyglfw_GetProcAddress(PyObject* module, PyObject* argument) {
    const char* name = PyUnicode_AsUTF8AndSize(argument, NULL);
    if (!name)
        return NULL;
    GLFWglproc proc = glfwGetProcAddress(name);
    return pyglfw_Check() < 0 ? NULL : PyLong_FromVoidPtr((void*)proc);
}

// The first error GLFW reported and nobody raised yet, as (code, description), or None. Wrappers
// raise errors themselves, so this is mostly None.
static PyObject* pyglfw_GetError(PyObject* module, PyObject* unused) {
    if (pyglfw_Check() == 0)
        Py_RETURN_NONE;
    PyObject* raised = PyErr_GetRaisedException();
    PyObject* code   = raised ? PyObject_GetAttrString(raised, "code") : NULL;
    PyObject* text   = raised ? PyObject_Str(raised) : NULL;
    PyObject* result = code && text ? Py_BuildValue("(OO)", code, text) : NULL;
    if (!result)
        PyErr_SetRaisedException(raised);
    else
        Py_DECREF(raised);
    Py_XDECREF(code);
    Py_XDECREF(text);
    return result;
}

static PyMethodDef pyglfw_Methods[] = {
    {"init",                       pyglfw_Init,                   METH_NOARGS,   "init()"},
    {"terminate",                  pyglfw_Terminate,              METH_NOARGS,   "terminate(): every window, cursor and monitor object loses its handle"},
    {"init_hint",                  PYGLFW_FAST pyglfw_InitHint,   METH_FASTCALL, "init_hint(hint, value)"},
    {"get_version",                pyglfw_GetVersion,             METH_NOARGS,   "get_version() -> (major, minor, revision)"},
    {"get_version_string",         pyglfw_GetVersionString,       METH_NOARGS,   "get_version_string() -> str"},
    {"get_error",                  pyglfw_GetError,               METH_NOARGS,   "get_error() -> (code, description) | None"},
    {"get_platform",               pyglfw_GetPlatform,            METH_NOARGS,   "get_platform() -> PLATFORM_*"},
    {"platform_supported",         pyglfw_PlatformSupported,      METH_O,        "platform_supported(platform) -> bool"},
    {"poll_events",                pyglfw_PollEvents,             METH_NOARGS,   "poll_events()"},
    {"wait_events",                PYGLFW_FAST pyglfw_WaitEvents, METH_FASTCALL, "wait_events(timeout=None)"},
    {"wait_events_timeout",        pyglfw_WaitEventsTimeout,      METH_O,        "wait_events_timeout(timeout)"},
    {"post_empty_event",           pyglfw_PostEmptyEvent,         METH_NOARGS,   "post_empty_event()"},
    {"raw_mouse_motion_supported", pyglfw_RawMouseMotionSupported, METH_NOARGS,  "raw_mouse_motion_supported() -> bool"},
    {"get_key_name",               PYGLFW_FAST pyglfw_GetKeyName, METH_FASTCALL, "get_key_name(key, scancode=0) -> str | None"},
    {"get_key_scancode",           pyglfw_GetKeyScancode,         METH_O,        "get_key_scancode(key) -> int"},
    {"get_clipboard_string",       pyglfw_GetClipboardString,     METH_NOARGS,   "get_clipboard_string() -> str | None"},
    {"set_clipboard_string",       pyglfw_SetClipboardString,     METH_O,        "set_clipboard_string(text)"},
    {"get_time",                   pyglfw_GetTime,                METH_NOARGS,   "get_time() -> float seconds"},
    {"set_time",                   pyglfw_SetTime,                METH_O,        "set_time(seconds)"},
    {"get_timer_value",            pyglfw_GetTimerValue,          METH_NOARGS,   "get_timer_value() -> int"},
    {"get_timer_frequency",        pyglfw_GetTimerFrequency,      METH_NOARGS,   "get_timer_frequency() -> int, per second"},
    {"swap_interval",              pyglfw_SwapInterval,           METH_O,        "swap_interval(interval): of the current context"},
    {"extension_supported",        pyglfw_ExtensionSupported,     METH_O,        "extension_supported(name) -> bool"},
    {"get_proc_address",           pyglfw_GetProcAddress,         METH_O,        "get_proc_address(name) -> int"},
    {NULL},
};

static int pyglfw_Exec(PyObject* module) {
    if (!pyglfw_Math && !(pyglfw_Math = jora_ImportMath()))
        return -1;
    if (!pyglfw_Error && !(pyglfw_Error = PyErr_NewExceptionWithDoc("jora.glfw.Error",
            "A GLFW error; its GLFW error code in .code.", PyExc_RuntimeError, NULL)))
        return -1;
    glfwSetErrorCallback(pyglfw_OnError);                   // allowed before init
    if (PyModule_AddObjectRef(module, "Error", pyglfw_Error) < 0 ||
        pyglfwWindow_Define(module) < 0 ||
        pyglfwMonitor_Define(module) < 0 ||
        pyglfwCursor_Define(module) < 0 ||
        PyModule_AddFunctions(module, pyglfw_JoystickMethods) < 0)
        return -1;
    // jora.gl.load(LOADER) loads GL through glfwGetProcAddress of the current context.
    PyObject* loader = PyCapsule_New((void*)glfwGetProcAddress, JORA_LOADER_CAPSULE, NULL);
    if (!loader || PyModule_AddObjectRef(module, "LOADER", loader) < 0) {
        Py_XDECREF(loader);
        return -1;
    }
    Py_DECREF(loader);
    for (int i = 0; pyglfw_Constants[i].name; ++i)
        if (PyModule_AddIntConstant(module, pyglfw_Constants[i].name, (long)pyglfw_Constants[i].value) < 0)
            return -1;
    return 0;
}

static PyModuleDef_Slot pyglfw_Slots[] = {
    {Py_mod_exec, pyglfw_Exec},
    {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED},
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};

static PyModuleDef pyglfw_Module = {
    PyModuleDef_HEAD_INIT,
    .m_name    = "jora.glfw",
    .m_doc     = "GLFW 3.4: windows, contexts, monitors, input, joysticks. Handles are objects, the rest functions.",
    .m_size    = 0,
    .m_methods = pyglfw_Methods,
    .m_slots   = pyglfw_Slots,
};

PyMODINIT_FUNC PyInit_glfw(void) {
    return PyModuleDef_Init(&pyglfw_Module);
}
