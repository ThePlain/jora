#include <window.h>
#include <cursor.h>
#include <monitor.h>

PyTypeObject* pyglfwWindow_Type = NULL;

static pyglfwWindow* pyglfwWindow_All = NULL;

#define PYGLFW_FAST (PyCFunction)(void (*)(void))

static void pyglfwWindow_Link(pyglfwWindow* self) {
    self->prev = NULL;
    self->next = pyglfwWindow_All;
    if (pyglfwWindow_All)
        pyglfwWindow_All->prev = self;
    pyglfwWindow_All = self;
}

static void pyglfwWindow_Unlink(pyglfwWindow* self) {
    if (self->prev)
        self->prev->next = self->next;
    else if (pyglfwWindow_All == self)
        pyglfwWindow_All = self->next;
    if (self->next)
        self->next->prev = self->prev;
    self->prev = self->next = NULL;
}

// terminate() destroys every window: the objects keep living without a handle.
void pyglfwWindow_Forget(void) {
    for (pyglfwWindow* window = pyglfwWindow_All; window; window = window->next)
        window->handle = NULL;
}

PyObject* pyglfwWindow_From(GLFWwindow* handle) {
    PyObject* window = handle ? (PyObject*)glfwGetWindowUserPointer(handle) : NULL;
    return Py_NewRef(window ? window : Py_None);
}

static GLFWwindow* pyglfwWindow_Handle(PyObject* self) {
    GLFWwindow* handle = ((pyglfwWindow*)self)->handle;
    if (!handle)
        PyErr_SetString(PyExc_RuntimeError, "the window is destroyed");
    return handle;
}

// trampolines ----------------------------------------------------------------------------------

#define PYGLFW_BEGIN(which)                                                       \
    pyglfwWindow* self = (pyglfwWindow*)glfwGetWindowUserPointer(handle);        \
    if (!self)                                                                    \
        return;                                                                   \
    PyGILState_STATE gil      = PyGILState_Ensure();                              \
    PyObject*        callable = self->callbacks[which];                           \
    if (callable) {                                                               \
        Py_INCREF((PyObject*)self);                                               \
        Py_INCREF(callable);

#define PYGLFW_END                                                                \
        Py_DECREF(callable);                                                      \
        Py_DECREF((PyObject*)self);                                               \
    }                                                                             \
    PyGILState_Release(gil);

static void pyglfwWindow_OnPos(GLFWwindow* handle, int x, int y) {
    PYGLFW_BEGIN(PYGLFW_POS)
    pyglfw_Invoke(callable, Py_BuildValue("(Oii)", self, x, y));
    PYGLFW_END
}

static void pyglfwWindow_OnSize(GLFWwindow* handle, int width, int height) {
    PYGLFW_BEGIN(PYGLFW_SIZE)
    pyglfw_Invoke(callable, Py_BuildValue("(Oii)", self, width, height));
    PYGLFW_END
}

static void pyglfwWindow_OnClose(GLFWwindow* handle) {
    PYGLFW_BEGIN(PYGLFW_CLOSE)
    pyglfw_Invoke(callable, Py_BuildValue("(O)", self));
    PYGLFW_END
}

static void pyglfwWindow_OnRefresh(GLFWwindow* handle) {
    PYGLFW_BEGIN(PYGLFW_REFRESH)
    pyglfw_Invoke(callable, Py_BuildValue("(O)", self));
    PYGLFW_END
}

static void pyglfwWindow_OnFocus(GLFWwindow* handle, int focused) {
    PYGLFW_BEGIN(PYGLFW_FOCUS)
    pyglfw_Invoke(callable, Py_BuildValue("(ON)", self, PyBool_FromLong(focused)));
    PYGLFW_END
}

static void pyglfwWindow_OnIconify(GLFWwindow* handle, int iconified) {
    PYGLFW_BEGIN(PYGLFW_ICONIFY)
    pyglfw_Invoke(callable, Py_BuildValue("(ON)", self, PyBool_FromLong(iconified)));
    PYGLFW_END
}

static void pyglfwWindow_OnMaximize(GLFWwindow* handle, int maximized) {
    PYGLFW_BEGIN(PYGLFW_MAXIMIZE)
    pyglfw_Invoke(callable, Py_BuildValue("(ON)", self, PyBool_FromLong(maximized)));
    PYGLFW_END
}

static void pyglfwWindow_OnFramebufferSize(GLFWwindow* handle, int width, int height) {
    PYGLFW_BEGIN(PYGLFW_FRAMEBUFFER_SIZE)
    pyglfw_Invoke(callable, Py_BuildValue("(Oii)", self, width, height));
    PYGLFW_END
}

static void pyglfwWindow_OnContentScale(GLFWwindow* handle, float x, float y) {
    PYGLFW_BEGIN(PYGLFW_CONTENT_SCALE)
    pyglfw_Invoke(callable, Py_BuildValue("(Odd)", self, (double)x, (double)y));
    PYGLFW_END
}

static void pyglfwWindow_OnKey(GLFWwindow* handle, int key, int scancode, int action, int mods) {
    PYGLFW_BEGIN(PYGLFW_KEY)
    pyglfw_Invoke(callable, Py_BuildValue("(Oiiii)", self, key, scancode, action, mods));
    PYGLFW_END
}

// The character as a one-character str (GLFW gives its code point).
static void pyglfwWindow_OnChar(GLFWwindow* handle, unsigned int codepoint) {
    PYGLFW_BEGIN(PYGLFW_CHAR)
    pyglfw_Invoke(callable, Py_BuildValue("(OC)", self, (int)codepoint));
    PYGLFW_END
}

static void pyglfwWindow_OnMouseButton(GLFWwindow* handle, int button, int action, int mods) {
    PYGLFW_BEGIN(PYGLFW_MOUSE_BUTTON)
    pyglfw_Invoke(callable, Py_BuildValue("(Oiii)", self, button, action, mods));
    PYGLFW_END
}

static void pyglfwWindow_OnCursorPos(GLFWwindow* handle, double x, double y) {
    PYGLFW_BEGIN(PYGLFW_CURSOR_POS)
    pyglfw_Invoke(callable, Py_BuildValue("(Odd)", self, x, y));
    PYGLFW_END
}

static void pyglfwWindow_OnCursorEnter(GLFWwindow* handle, int entered) {
    PYGLFW_BEGIN(PYGLFW_CURSOR_ENTER)
    pyglfw_Invoke(callable, Py_BuildValue("(ON)", self, PyBool_FromLong(entered)));
    PYGLFW_END
}

static void pyglfwWindow_OnScroll(GLFWwindow* handle, double x, double y) {
    PYGLFW_BEGIN(PYGLFW_SCROLL)
    pyglfw_Invoke(callable, Py_BuildValue("(Odd)", self, x, y));
    PYGLFW_END
}

// The paths as a list of str.
static void pyglfwWindow_OnDrop(GLFWwindow* handle, int count, const char** paths) {
    PYGLFW_BEGIN(PYGLFW_DROP)
    PyObject* list = PyList_New(count);
    for (int i = 0; list && i < count; ++i) {
        PyObject* path = PyUnicode_FromString(paths[i]);
        if (!path) {
            Py_CLEAR(list);
            break;
        }
        PyList_SetItem(list, i, path);
    }
    pyglfw_Invoke(callable, list ? Py_BuildValue("(ON)", self, list) : NULL);
    PYGLFW_END
}

static void pyglfwWindow_Install(GLFWwindow* handle) {
    glfwSetWindowPosCallback(handle, pyglfwWindow_OnPos);
    glfwSetWindowSizeCallback(handle, pyglfwWindow_OnSize);
    glfwSetWindowCloseCallback(handle, pyglfwWindow_OnClose);
    glfwSetWindowRefreshCallback(handle, pyglfwWindow_OnRefresh);
    glfwSetWindowFocusCallback(handle, pyglfwWindow_OnFocus);
    glfwSetWindowIconifyCallback(handle, pyglfwWindow_OnIconify);
    glfwSetWindowMaximizeCallback(handle, pyglfwWindow_OnMaximize);
    glfwSetFramebufferSizeCallback(handle, pyglfwWindow_OnFramebufferSize);
    glfwSetWindowContentScaleCallback(handle, pyglfwWindow_OnContentScale);
    glfwSetKeyCallback(handle, pyglfwWindow_OnKey);
    glfwSetCharCallback(handle, pyglfwWindow_OnChar);
    glfwSetMouseButtonCallback(handle, pyglfwWindow_OnMouseButton);
    glfwSetCursorPosCallback(handle, pyglfwWindow_OnCursorPos);
    glfwSetCursorEnterCallback(handle, pyglfwWindow_OnCursorEnter);
    glfwSetScrollCallback(handle, pyglfwWindow_OnScroll);
    glfwSetDropCallback(handle, pyglfwWindow_OnDrop);
}

// lifetime -------------------------------------------------------------------------------------

static void pyglfwWindow_Release(pyglfwWindow* self) {
    if (!self->handle)
        return;
    glfwSetWindowUserPointer(self->handle, NULL);
    glfwDestroyWindow(self->handle);
    self->handle = NULL;
}

static int pyglfwWindow_Traverse(PyObject* self, visitproc visit, void* arg) {
    pyglfwWindow* window = (pyglfwWindow*)self;
    Py_VISIT(Py_TYPE(self));
    for (int i = 0; i < PYGLFW_CALLBACKS; ++i)
        Py_VISIT(window->callbacks[i]);
    Py_VISIT(window->cursor);
    return 0;
}

static int pyglfwWindow_Clear(PyObject* self) {
    pyglfwWindow* window = (pyglfwWindow*)self;
    for (int i = 0; i < PYGLFW_CALLBACKS; ++i)
        Py_CLEAR(window->callbacks[i]);
    Py_CLEAR(window->cursor);
    return 0;
}

static void pyglfwWindow_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    PyObject* raised = PyErr_GetRaisedException();
    pyglfwWindow_Unlink((pyglfwWindow*)self);
    pyglfwWindow_Release((pyglfwWindow*)self);
    if (pyglfw_Check() < 0)
        PyErr_WriteUnraisable(NULL);
    PyErr_SetRaisedException(raised);
    pyglfwWindow_Clear(self);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

static PyObject* pyglfwWindow_Destroy(PyObject* self, PyObject* unused) {
    pyglfwWindow_Release((pyglfwWindow*)self);
    pyglfwWindow_Clear(self);
    return pyglfw_Done();
}

static PyObject* pyglfwWindow_Repr(PyObject* self) {
    GLFWwindow* handle = ((pyglfwWindow*)self)->handle;
    if (!handle)
        return PyUnicode_FromString("Window(destroyed)");
    const char* text  = glfwGetWindowTitle(handle);
    PyObject*   title = pyglfw_Check() < 0 ? NULL : PyUnicode_FromString(text ? text : "");
    if (!title)
        return NULL;
    PyObject* result = PyUnicode_FromFormat("Window(%R)", title);
    Py_DECREF(title);
    return result;
}

// create_window(width, height, title, monitor=None, share=None)
static PyObject* pyglfw_CreateWindow(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"width", "height", "title", "monitor", "share", NULL};
    PyObject* given[5];
    int       width = 0, height = 0;
    if (jora_Arguments("create_window", args, nargs, kwnames, keywords, 3, given) < 0 || jora_Int(given[0], &width) < 0 ||
        jora_Int(given[1], &height) < 0)
        return NULL;
    const char* title = PyUnicode_AsUTF8AndSize(given[2], NULL);
    if (!title)
        return NULL;
    GLFWmonitor* monitor = NULL;
    GLFWwindow*  share   = NULL;
    if (given[3] && given[3] != Py_None) {
        if (jora_Instance("create_window", 4, given[3], pyglfwMonitor_Type) < 0 || !(monitor = pyglfwMonitor_Handle(given[3])))
            return NULL;
    }
    if (given[4] && given[4] != Py_None) {
        if (jora_Instance("create_window", 5, given[4], pyglfwWindow_Type) < 0 || !(share = pyglfwWindow_Handle(given[4])))
            return NULL;
    }

    pyglfwWindow* self = (pyglfwWindow*)PyType_GenericAlloc(pyglfwWindow_Type, 0);
    if (!self)
        return NULL;
    GLFWwindow* handle = NULL;
    Py_BEGIN_ALLOW_THREADS
    handle = glfwCreateWindow(width, height, title, monitor, share);
    Py_END_ALLOW_THREADS
    self->handle = handle;
    if (pyglfw_Check() < 0 || !self->handle) {
        if (!PyErr_Occurred())
            PyErr_SetString(pyglfw_Error, "unable to create the window");
        Py_DECREF(self);
        return NULL;
    }
    glfwSetWindowUserPointer(self->handle, self);
    pyglfwWindow_Install(self->handle);
    pyglfwWindow_Link(self);
    return (PyObject*)self;
}

static PyObject* pyglfw_GetCurrentContext(PyObject* module, PyObject* unused) {
    return pyglfwWindow_From(glfwGetCurrentContext());
}

static PyObject* pyglfw_DefaultWindowHints(PyObject* module, PyObject* unused) {
    glfwDefaultWindowHints();
    return pyglfw_Done();
}

static PyObject* pyglfw_WindowHint(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int hint = 0, value = 0;
    if (jora_Positional("window_hint", nargs, 2, 2) < 0 || jora_Int(args[0], &hint) < 0 || jora_Int(args[1], &value) < 0)
        return NULL;
    glfwWindowHint(hint, value);
    return pyglfw_Done();
}

static PyObject* pyglfw_WindowHintString(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int hint = 0;
    if (jora_Positional("window_hint_string", nargs, 2, 2) < 0 || jora_Int(args[0], &hint) < 0)
        return NULL;
    const char* value = PyUnicode_AsUTF8AndSize(args[1], NULL);
    if (!value)
        return NULL;
    glfwWindowHintString(hint, value);
    return pyglfw_Done();
}

PyMethodDef pyglfw_WindowFunctions[] = {
    {"create_window",       PYGLFW_FAST pyglfw_CreateWindow,     METH_FASTCALL | METH_KEYWORDS,
        "create_window(width, height, title, monitor=None, share=None) -> Window"},
    {"get_current_context", pyglfw_GetCurrentContext,             METH_NOARGS,   "get_current_context() -> Window | None"},
    {"default_window_hints", pyglfw_DefaultWindowHints,           METH_NOARGS,   "default_window_hints()"},
    {"window_hint",         PYGLFW_FAST pyglfw_WindowHint,       METH_FASTCALL, "window_hint(hint, value)"},
    {"window_hint_string",  PYGLFW_FAST pyglfw_WindowHintString, METH_FASTCALL, "window_hint_string(hint, value)"},
    {NULL},
};

// properties -----------------------------------------------------------------------------------

static PyObject* pyglfwWindow_GetShouldClose(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    int value = glfwWindowShouldClose(handle);
    return pyglfw_Check() < 0 ? NULL : PyBool_FromLong(value);
}

static int pyglfwWindow_SetShouldClose(PyObject* self, PyObject* value, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    int         flag   = value ? PyObject_IsTrue(value) : -1;
    if (!handle || flag < 0) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    glfwSetWindowShouldClose(handle, flag);
    return pyglfw_Check();
}

static PyObject* pyglfwWindow_GetTitle(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    const char* title = glfwGetWindowTitle(handle);
    if (pyglfw_Check() < 0)
        return NULL;
    return PyUnicode_FromString(title ? title : "");
}

static int pyglfwWindow_SetTitle(PyObject* self, PyObject* value, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return -1;
    const char* title = value ? PyUnicode_AsUTF8AndSize(value, NULL) : NULL;
    if (!title) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    glfwSetWindowTitle(handle, title);
    return pyglfw_Check();
}

// pos, size, framebuffer_size: int pairs (closure picks which).
enum { PYGLFW_PAIR_POS, PYGLFW_PAIR_SIZE, PYGLFW_PAIR_FRAMEBUFFER };

static PyObject* pyglfwWindow_GetPair(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    int a = 0, b = 0;
    switch ((intptr_t)closure) {
        case PYGLFW_PAIR_POS:         glfwGetWindowPos(handle, &a, &b); break;
        case PYGLFW_PAIR_SIZE:        glfwGetWindowSize(handle, &a, &b); break;
        case PYGLFW_PAIR_FRAMEBUFFER: glfwGetFramebufferSize(handle, &a, &b); break;
    }
    return pyglfw_Check() < 0 ? NULL : pyglfw_IVec2(a, b);
}

static int pyglfwWindow_SetPair(PyObject* self, PyObject* value, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    int         a = 0, b = 0;
    if (!handle || pyglfw_Pair(value, &a, &b) < 0)
        return -1;
    if ((intptr_t)closure == PYGLFW_PAIR_POS)
        glfwSetWindowPos(handle, a, b);
    else
        glfwSetWindowSize(handle, a, b);
    return pyglfw_Check();
}

static PyObject* pyglfwWindow_GetFrameSize(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    int left = 0, top = 0, right = 0, bottom = 0;
    glfwGetWindowFrameSize(handle, &left, &top, &right, &bottom);
    return pyglfw_Check() < 0 ? NULL : pyglfw_IVec4(left, top, right, bottom);
}

static PyObject* pyglfwWindow_GetContentScale(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    float x = 0, y = 0;
    glfwGetWindowContentScale(handle, &x, &y);
    return pyglfw_Check() < 0 ? NULL : pyglfw_FVec2(x, y);
}

static PyObject* pyglfwWindow_GetOpacity(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    float opacity = glfwGetWindowOpacity(handle);
    return pyglfw_Check() < 0 ? NULL : PyFloat_FromDouble(opacity);
}

static int pyglfwWindow_SetOpacity(PyObject* self, PyObject* value, void* closure) {
    GLFWwindow* handle  = pyglfwWindow_Handle(self);
    float       opacity = 0;
    if (!handle || !value || jora_Float(value, &opacity) < 0) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    glfwSetWindowOpacity(handle, opacity);
    return pyglfw_Check();
}

static PyObject* pyglfwWindow_GetMonitor(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    GLFWmonitor* monitor = glfwGetWindowMonitor(handle);
    return pyglfw_Check() < 0 ? NULL : pyglfwMonitor_From(monitor);
}

static PyObject* pyglfwWindow_GetCursorPos(PyObject* self, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    double x = 0, y = 0;
    glfwGetCursorPos(handle, &x, &y);
    return pyglfw_Check() < 0 ? NULL : pyglfw_FVec2(x, y);
}

static int pyglfwWindow_SetCursorPos(PyObject* self, PyObject* value, void* closure) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return -1;
    if (!value || PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 2) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "expected two numbers");
        return -1;
    }
    double xy[2];
    for (int i = 0; i < 2; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = jora_Double(item, &xy[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    glfwSetCursorPos(handle, xy[0], xy[1]);
    return pyglfw_Check();
}

static PyObject* pyglfwWindow_GetCallback(PyObject* self, void* closure) {
    PyObject* callable = ((pyglfwWindow*)self)->callbacks[(intptr_t)closure];
    return Py_NewRef(callable ? callable : Py_None);
}

static int pyglfwWindow_SetCallback(PyObject* self, PyObject* value, void* closure) {
    if (value && value != Py_None && !PyCallable_Check(value)) {
        PyErr_SetString(PyExc_TypeError, "a callback is a callable or None");
        return -1;
    }
    PyObject** slot = &((pyglfwWindow*)self)->callbacks[(intptr_t)closure];
    PyObject*  old  = *slot;
    *slot           = value && value != Py_None ? Py_NewRef(value) : NULL;
    Py_XDECREF(old);
    return 0;
}

// methods --------------------------------------------------------------------------------------

#define PYGLFW_ACTION(Name, call)                                         \
    static PyObject* Name(PyObject* self, PyObject* unused) {             \
        GLFWwindow* handle = pyglfwWindow_Handle(self);                   \
        if (!handle)                                                      \
            return NULL;                                                  \
        call(handle);                                                     \
        return pyglfw_Done();                                             \
    }

PYGLFW_ACTION(pyglfwWindow_Iconify,          glfwIconifyWindow)
PYGLFW_ACTION(pyglfwWindow_Restore,          glfwRestoreWindow)
PYGLFW_ACTION(pyglfwWindow_Maximize,         glfwMaximizeWindow)
PYGLFW_ACTION(pyglfwWindow_Show,             glfwShowWindow)
PYGLFW_ACTION(pyglfwWindow_Hide,             glfwHideWindow)
PYGLFW_ACTION(pyglfwWindow_Focus,            glfwFocusWindow)
PYGLFW_ACTION(pyglfwWindow_RequestAttention, glfwRequestWindowAttention)
PYGLFW_ACTION(pyglfwWindow_MakeContextCurrent, glfwMakeContextCurrent)

static PyObject* pyglfwWindow_SwapBuffers(PyObject* self, PyObject* unused) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    Py_BEGIN_ALLOW_THREADS                                  // vsync blocks here
    glfwSwapBuffers(handle);
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

// set_icon(images | None): images as (width, height, pixels); None for the default icon.
static PyObject* pyglfwWindow_SetIcon(PyObject* self, PyObject* images) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    if (images == Py_None) {
        glfwSetWindowIcon(handle, 0, NULL);
        return pyglfw_Done();
    }
    PyObject* list = PySequence_List(images);
    if (!list)
        return NULL;
    Py_ssize_t count = PyList_Size(list);
    GLFWimage* icons = PyMem_Calloc((size_t)(count ? count : 1), sizeof(GLFWimage));
    Py_buffer* views = PyMem_Calloc((size_t)(count ? count : 1), sizeof(Py_buffer));
    Py_ssize_t made  = 0;
    PyObject*  result = NULL;
    if (!icons || !views)
        PyErr_NoMemory();
    else {
        while (made < count && pyglfw_Image(PyList_GetItem(list, made), &icons[made], &views[made]) == 0)
            ++made;
        if (made == count) {
            glfwSetWindowIcon(handle, (int)count, icons);
            result = pyglfw_Done();
        }
    }
    for (Py_ssize_t i = 0; i < made; ++i)
        PyBuffer_Release(&views[i]);
    PyMem_Free(icons);
    PyMem_Free(views);
    Py_DECREF(list);
    return result;
}

static int pyglfwWindow_Ints(const char* name, PyObject* const* args, Py_ssize_t nargs, Py_ssize_t count, int* out) {
    if (jora_Positional(name, nargs, count, count) < 0)
        return -1;
    for (Py_ssize_t i = 0; i < count; ++i)
        if (jora_Int(args[i], &out[i]) < 0)
            return -1;
    return 0;
}

static PyObject* pyglfwWindow_SetSizeLimits(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    int         v[4];
    if (!handle || pyglfwWindow_Ints("set_size_limits", args, nargs, 4, v) < 0)
        return NULL;
    glfwSetWindowSizeLimits(handle, v[0], v[1], v[2], v[3]);
    return pyglfw_Done();
}

static PyObject* pyglfwWindow_SetAspectRatio(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    int         v[2];
    if (!handle || pyglfwWindow_Ints("set_aspect_ratio", args, nargs, 2, v) < 0)
        return NULL;
    glfwSetWindowAspectRatio(handle, v[0], v[1]);
    return pyglfw_Done();
}

// set_monitor(monitor | None, xpos, ypos, width, height, refresh_rate)
static PyObject* pyglfwWindow_SetMonitor(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    int         v[5];
    if (!handle || jora_Positional("set_monitor", nargs, 6, 6) < 0 || pyglfwWindow_Ints("set_monitor", args + 1, 5, 5, v) < 0)
        return NULL;
    GLFWmonitor* monitor = NULL;
    if (args[0] != Py_None) {
        if (jora_Instance("set_monitor", 1, args[0], pyglfwMonitor_Type) < 0 || !(monitor = pyglfwMonitor_Handle(args[0])))
            return NULL;
    }
    Py_BEGIN_ALLOW_THREADS                                  // a mode switch; callbacks take the GIL back
    glfwSetWindowMonitor(handle, monitor, v[0], v[1], v[2], v[3], v[4]);
    Py_END_ALLOW_THREADS
    return pyglfw_Done();
}

// get_attrib / get_input_mode / get_key / get_mouse_button: one int in, one int out.
#define PYGLFW_QUERY(Name, call)                                          \
    static PyObject* Name(PyObject* self, PyObject* argument) {           \
        GLFWwindow* handle = pyglfwWindow_Handle(self);                   \
        int         which  = 0;                                           \
        if (!handle || jora_Int(argument, &which) < 0)                    \
            return NULL;                                                  \
        int value = call(handle, which);                                  \
        return pyglfw_Check() < 0 ? NULL : PyLong_FromLong(value);        \
    }

PYGLFW_QUERY(pyglfwWindow_GetAttrib,      glfwGetWindowAttrib)
PYGLFW_QUERY(pyglfwWindow_GetInputMode,   glfwGetInputMode)
PYGLFW_QUERY(pyglfwWindow_GetKey,         glfwGetKey)
PYGLFW_QUERY(pyglfwWindow_GetMouseButton, glfwGetMouseButton)

#define PYGLFW_ASSIGN(Name, label, call)                                                       \
    static PyObject* Name(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {           \
        GLFWwindow* handle = pyglfwWindow_Handle(self);                                        \
        int         v[2];                                                                      \
        if (!handle || pyglfwWindow_Ints(label, args, nargs, 2, v) < 0)                        \
            return NULL;                                                                       \
        call(handle, v[0], v[1]);                                                              \
        return pyglfw_Done();                                                                  \
    }

PYGLFW_ASSIGN(pyglfwWindow_SetAttrib,    "set_attrib",     glfwSetWindowAttrib)
PYGLFW_ASSIGN(pyglfwWindow_SetInputMode, "set_input_mode", glfwSetInputMode)

static PyObject* pyglfwWindow_SetCursor(PyObject* self, PyObject* cursor) {
    GLFWwindow* handle = pyglfwWindow_Handle(self);
    if (!handle)
        return NULL;
    GLFWcursor* native = NULL;
    if (cursor != Py_None) {
        if (jora_Instance("set_cursor", 1, cursor, pyglfwCursor_Type) < 0 || !(native = pyglfwCursor_Handle(cursor)))
            return NULL;
    }
    glfwSetCursor(handle, native);
    PyObject* old                  = ((pyglfwWindow*)self)->cursor;
    ((pyglfwWindow*)self)->cursor = cursor != Py_None ? Py_NewRef(cursor) : NULL;
    Py_XDECREF(old);
    return pyglfw_Done();
}

#define PYGLFW_CALLBACK(name, which) \
    {name, pyglfwWindow_GetCallback, pyglfwWindow_SetCallback, "callable(window, ...) | None", (void*)(which)}

static PyGetSetDef pyglfwWindow_GetSet[] = {
    {"should_close",     pyglfwWindow_GetShouldClose,  pyglfwWindow_SetShouldClose, "the close flag",                  NULL},
    {"title",            pyglfwWindow_GetTitle,        pyglfwWindow_SetTitle,       "the title, UTF-8",                NULL},
    {"pos",              pyglfwWindow_GetPair,         pyglfwWindow_SetPair,        "the content area's corner",       (void*)PYGLFW_PAIR_POS},
    {"size",             pyglfwWindow_GetPair,         pyglfwWindow_SetPair,        "the content area's size, screen coordinates", (void*)PYGLFW_PAIR_SIZE},
    {"framebuffer_size", pyglfwWindow_GetPair,         NULL,                        "the framebuffer's size, pixels",  (void*)PYGLFW_PAIR_FRAMEBUFFER},
    {"frame_size",       pyglfwWindow_GetFrameSize,    NULL,                        "the frame: left, top, right, bottom", NULL},
    {"content_scale",    pyglfwWindow_GetContentScale, NULL,                        "the content scale",               NULL},
    {"opacity",          pyglfwWindow_GetOpacity,      pyglfwWindow_SetOpacity,     "the whole window's opacity",      NULL},
    {"monitor",          pyglfwWindow_GetMonitor,      NULL,                        "the full screen monitor, or None", NULL},
    {"cursor_pos",       pyglfwWindow_GetCursorPos,    pyglfwWindow_SetCursorPos,   "the cursor, content area coordinates", NULL},
    PYGLFW_CALLBACK("pos_callback",              PYGLFW_POS),
    PYGLFW_CALLBACK("size_callback",             PYGLFW_SIZE),
    PYGLFW_CALLBACK("close_callback",            PYGLFW_CLOSE),
    PYGLFW_CALLBACK("refresh_callback",          PYGLFW_REFRESH),
    PYGLFW_CALLBACK("focus_callback",            PYGLFW_FOCUS),
    PYGLFW_CALLBACK("iconify_callback",          PYGLFW_ICONIFY),
    PYGLFW_CALLBACK("maximize_callback",         PYGLFW_MAXIMIZE),
    PYGLFW_CALLBACK("framebuffer_size_callback", PYGLFW_FRAMEBUFFER_SIZE),
    PYGLFW_CALLBACK("content_scale_callback",    PYGLFW_CONTENT_SCALE),
    PYGLFW_CALLBACK("key_callback",              PYGLFW_KEY),
    PYGLFW_CALLBACK("char_callback",             PYGLFW_CHAR),
    PYGLFW_CALLBACK("mouse_button_callback",     PYGLFW_MOUSE_BUTTON),
    PYGLFW_CALLBACK("cursor_pos_callback",       PYGLFW_CURSOR_POS),
    PYGLFW_CALLBACK("cursor_enter_callback",     PYGLFW_CURSOR_ENTER),
    PYGLFW_CALLBACK("scroll_callback",           PYGLFW_SCROLL),
    PYGLFW_CALLBACK("drop_callback",             PYGLFW_DROP),
    {NULL},
};

static PyMethodDef pyglfwWindow_Methods[] = {
    {"destroy",              pyglfwWindow_Destroy,                       METH_NOARGS,   "destroy()"},
    {"make_context_current", pyglfwWindow_MakeContextCurrent,            METH_NOARGS,   "make_context_current()"},
    {"swap_buffers",         pyglfwWindow_SwapBuffers,                   METH_NOARGS,   "swap_buffers(): releases the GIL while it waits"},
    {"iconify",              pyglfwWindow_Iconify,                       METH_NOARGS,   "iconify()"},
    {"restore",              pyglfwWindow_Restore,                       METH_NOARGS,   "restore()"},
    {"maximize",             pyglfwWindow_Maximize,                      METH_NOARGS,   "maximize()"},
    {"show",                 pyglfwWindow_Show,                          METH_NOARGS,   "show()"},
    {"hide",                 pyglfwWindow_Hide,                          METH_NOARGS,   "hide()"},
    {"focus",                pyglfwWindow_Focus,                         METH_NOARGS,   "focus()"},
    {"request_attention",    pyglfwWindow_RequestAttention,              METH_NOARGS,   "request_attention()"},
    {"set_icon",             pyglfwWindow_SetIcon,                       METH_O,        "set_icon(images | None): images as (width, height, RGBA8 pixels)"},
    {"set_size_limits",      PYGLFW_FAST pyglfwWindow_SetSizeLimits,     METH_FASTCALL, "set_size_limits(min_width, min_height, max_width, max_height)"},
    {"set_aspect_ratio",     PYGLFW_FAST pyglfwWindow_SetAspectRatio,    METH_FASTCALL, "set_aspect_ratio(numerator, denominator)"},
    {"set_monitor",          PYGLFW_FAST pyglfwWindow_SetMonitor,        METH_FASTCALL, "set_monitor(monitor | None, xpos, ypos, width, height, refresh_rate)"},
    {"get_attrib",           pyglfwWindow_GetAttrib,                     METH_O,        "get_attrib(attrib) -> int"},
    {"set_attrib",           PYGLFW_FAST pyglfwWindow_SetAttrib,         METH_FASTCALL, "set_attrib(attrib, value)"},
    {"get_input_mode",       pyglfwWindow_GetInputMode,                  METH_O,        "get_input_mode(mode) -> int"},
    {"set_input_mode",       PYGLFW_FAST pyglfwWindow_SetInputMode,      METH_FASTCALL, "set_input_mode(mode, value)"},
    {"get_key",              pyglfwWindow_GetKey,                        METH_O,        "get_key(key) -> PRESS | RELEASE"},
    {"get_mouse_button",     pyglfwWindow_GetMouseButton,                METH_O,        "get_mouse_button(button) -> PRESS | RELEASE"},
    {"set_cursor",           pyglfwWindow_SetCursor,                     METH_O,        "set_cursor(cursor | None)"},
    {NULL},
};

static PyType_Slot pyglfwWindow_Slots[] = {
    {Py_tp_dealloc,  pyglfwWindow_Del},
    {Py_tp_traverse, pyglfwWindow_Traverse},
    {Py_tp_clear,    pyglfwWindow_Clear},
    {Py_tp_repr,     pyglfwWindow_Repr},
    {Py_tp_getset,   pyglfwWindow_GetSet},
    {Py_tp_methods,  pyglfwWindow_Methods},
    {Py_tp_doc,      "A GLFW window and its context; made by create_window()."},
    {0, NULL},
};

static PyType_Spec pyglfwWindow_Spec = {
    .name      = "jora.glfw.Window",
    .basicsize = sizeof(pyglfwWindow),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyglfwWindow_Slots,
};

int pyglfwWindow_Define(PyObject* module) {
    if (!pyglfwWindow_Type)
        pyglfwWindow_Type = (PyTypeObject*)PyType_FromSpec(&pyglfwWindow_Spec);
    if (!pyglfwWindow_Type || PyModule_AddObjectRef(module, "Window", (PyObject*)pyglfwWindow_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyglfw_WindowFunctions);
}
