#include <monitor.h>

PyTypeObject* pyglfwMonitor_Type   = NULL;
PyTypeObject* pyglfwVideoMode_Type = NULL;
PyObject*     pyglfw_MonitorCallback = NULL;

GLFWmonitor* pyglfwMonitor_Handle(PyObject* self) {
    GLFWmonitor* handle = ((pyglfwMonitor*)self)->handle;
    if (!handle)
        PyErr_SetString(PyExc_RuntimeError, "the monitor is disconnected");
    return handle;
}

// The object of a monitor: made on first sight, then found through the user pointer.
PyObject* pyglfwMonitor_From(GLFWmonitor* handle) {
    if (!handle)
        Py_RETURN_NONE;
    PyObject* known = (PyObject*)glfwGetMonitorUserPointer(handle);
    if (known)
        return Py_NewRef(known);
    pyglfwMonitor* self = (pyglfwMonitor*)PyType_GenericAlloc(pyglfwMonitor_Type, 0);
    if (!self)
        return NULL;
    self->handle = handle;
    glfwSetMonitorUserPointer(handle, Py_NewRef((PyObject*)self));     // GLFW's side holds one reference
    return (PyObject*)self;
}

static void pyglfwMonitor_Drop(GLFWmonitor* handle) {
    pyglfwMonitor* self = (pyglfwMonitor*)glfwGetMonitorUserPointer(handle);
    if (!self)
        return;
    glfwSetMonitorUserPointer(handle, NULL);
    self->handle = NULL;
    Py_DECREF(self);
}

// terminate() is about to go: every monitor object loses its handle and GLFW's reference.
void pyglfwMonitor_Forget(void) {
    int           count    = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    for (int i = 0; monitors && i < count; ++i)
        pyglfwMonitor_Drop(monitors[i]);
}

static void pyglfwMonitor_OnConfig(GLFWmonitor* handle, int event) {
    PyGILState_STATE gil     = PyGILState_Ensure();
    PyObject*        monitor = pyglfwMonitor_From(handle);
    if (!monitor)
        pyglfw_Defer(NULL);
    else if (pyglfw_MonitorCallback) {
        PyObject* callable = Py_NewRef(pyglfw_MonitorCallback);
        pyglfw_Invoke(callable, Py_BuildValue("(Oi)", monitor, event));
        Py_DECREF(callable);
    }
    if (event == GLFW_DISCONNECTED)
        pyglfwMonitor_Drop(handle);
    Py_XDECREF(monitor);
    PyGILState_Release(gil);
}

void pyglfwMonitor_Install(void) {
    glfwSetMonitorCallback(pyglfwMonitor_OnConfig);
}

static PyObject* pyglfwMonitor_Repr(PyObject* self) {
    GLFWmonitor* handle = ((pyglfwMonitor*)self)->handle;
    if (!handle)
        return PyUnicode_FromString("Monitor(disconnected)");
    const char* name = glfwGetMonitorName(handle);
    pyglfw_Check();
    PyErr_Clear();
    return PyUnicode_FromFormat("Monitor(%s)", name ? name : "?");
}

static PyObject* pyglfwMonitor_GetName(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    const char* name = glfwGetMonitorName(handle);
    return pyglfw_Check() < 0 ? NULL : PyUnicode_FromString(name ? name : "");
}

static PyObject* pyglfwMonitor_GetPos(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    int x = 0, y = 0;
    glfwGetMonitorPos(handle, &x, &y);
    return pyglfw_Check() < 0 ? NULL : pyglfw_IVec2(x, y);
}

static PyObject* pyglfwMonitor_GetWorkarea(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    int x = 0, y = 0, w = 0, h = 0;
    glfwGetMonitorWorkarea(handle, &x, &y, &w, &h);
    return pyglfw_Check() < 0 ? NULL : pyglfw_IRect(x, y, w, h);
}

static PyObject* pyglfwMonitor_GetPhysicalSize(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    int w = 0, h = 0;
    glfwGetMonitorPhysicalSize(handle, &w, &h);
    return pyglfw_Check() < 0 ? NULL : pyglfw_IVec2(w, h);
}

static PyObject* pyglfwMonitor_GetContentScale(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    float x = 0, y = 0;
    glfwGetMonitorContentScale(handle, &x, &y);
    return pyglfw_Check() < 0 ? NULL : pyglfw_FVec2(x, y);
}

static PyObject* pyglfw_VideoMode(const GLFWvidmode* mode) {
    PyObject* value = PyStructSequence_New(pyglfwVideoMode_Type);
    if (!value)
        return NULL;
    int fields[6] = {mode->width, mode->height, mode->redBits, mode->greenBits, mode->blueBits, mode->refreshRate};
    for (int i = 0; i < 6; ++i) {
        PyObject* field = PyLong_FromLong(fields[i]);
        if (!field) {
            Py_DECREF(value);
            return NULL;
        }
        PyStructSequence_SetItem(value, i, field);
    }
    return value;
}

static PyObject* pyglfwMonitor_GetVideoMode(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    const GLFWvidmode* mode = glfwGetVideoMode(handle);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!mode)
        Py_RETURN_NONE;
    return pyglfw_VideoMode(mode);
}

static PyObject* pyglfwMonitor_GetVideoModes(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    int                count = 0;
    const GLFWvidmode* modes = glfwGetVideoModes(handle, &count);
    if (pyglfw_Check() < 0)
        return NULL;
    PyObject* result = PyTuple_New(modes ? count : 0);
    for (int i = 0; result && modes && i < count; ++i) {
        PyObject* mode = pyglfw_VideoMode(&modes[i]);
        if (!mode)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, mode);
    }
    return result;
}

// The gamma ramp as (red, green, blue), each a tuple of ints.
static PyObject* pyglfwMonitor_GetGammaRamp(PyObject* self, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return NULL;
    const GLFWgammaramp* ramp = glfwGetGammaRamp(handle);
    if (pyglfw_Check() < 0)
        return NULL;
    if (!ramp)
        Py_RETURN_NONE;
    const unsigned short* channels[3] = {ramp->red, ramp->green, ramp->blue};
    PyObject*             result      = PyTuple_New(3);
    for (int c = 0; result && c < 3; ++c) {
        PyObject* channel = PyTuple_New(ramp->size);
        for (unsigned int i = 0; channel && i < ramp->size; ++i) {
            PyObject* level = PyLong_FromLong(channels[c][i]);
            if (!level)
                Py_CLEAR(channel);
            else
                PyTuple_SetItem(channel, i, level);
        }
        if (!channel)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, c, channel);
    }
    return result;
}

static int pyglfwMonitor_SetGammaRamp(PyObject* self, PyObject* value, void* closure) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    if (!handle)
        return -1;
    if (!value || PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 3) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "a gamma ramp is (red, green, blue)");
        return -1;
    }
    PyObject*       channels[3] = {NULL, NULL, NULL};
    unsigned short* levels      = NULL;
    Py_ssize_t      size        = -1;
    int             result      = -1;
    for (int c = 0; c < 3; ++c) {
        PyObject* item = PySequence_GetItem(value, c);
        channels[c]    = item ? PySequence_Tuple(item) : NULL;
        Py_XDECREF(item);
        if (!channels[c])
            goto done;
        Py_ssize_t length = PyTuple_Size(channels[c]);
        if (size >= 0 && length != size) {
            PyErr_SetString(PyExc_ValueError, "the three channels need the same size");
            goto done;
        }
        size = length;
    }
    levels = PyMem_Calloc((size_t)(3 * size + 1), sizeof(unsigned short));
    if (!levels) {
        PyErr_NoMemory();
        goto done;
    }
    for (int c = 0; c < 3; ++c) {
        for (Py_ssize_t i = 0; i < size; ++i) {
            unsigned int level = 0;
            if (jora_UInt(PyTuple_GetItem(channels[c], i), &level) < 0)
                goto done;
            if (level > 0xFFFF) {
                PyErr_SetString(PyExc_OverflowError, "a gamma level is 16 bits");
                goto done;
            }
            levels[c * size + i] = (unsigned short)level;
        }
    }
    GLFWgammaramp ramp = {levels, levels + size, levels + 2 * size, (unsigned int)size};
    glfwSetGammaRamp(handle, &ramp);
    result = pyglfw_Check();
done:
    for (int c = 0; c < 3; ++c)
        Py_XDECREF(channels[c]);
    PyMem_Free(levels);
    return result;
}

static PyObject* pyglfwMonitor_SetGamma(PyObject* self, PyObject* argument) {
    GLFWmonitor* handle = pyglfwMonitor_Handle(self);
    float        gamma  = 0;
    if (!handle || jora_Float(argument, &gamma) < 0)
        return NULL;
    glfwSetGamma(handle, gamma);
    return pyglfw_Done();
}

static PyObject* pyglfwMonitor_GetConnected(PyObject* self, void* closure) {
    return PyBool_FromLong(((pyglfwMonitor*)self)->handle != NULL);
}

static PyGetSetDef pyglfwMonitor_GetSet[] = {
    {"connected",     pyglfwMonitor_GetConnected,    NULL,                       "False once disconnected or terminated", NULL},
    {"name",          pyglfwMonitor_GetName,         NULL,                       "the name, UTF-8",                      NULL},
    {"pos",           pyglfwMonitor_GetPos,          NULL,                       "the virtual position, screen coordinates", NULL},
    {"workarea",      pyglfwMonitor_GetWorkarea,     NULL,                       "the area not taken by task bars",      NULL},
    {"physical_size", pyglfwMonitor_GetPhysicalSize, NULL,                       "millimetres",                          NULL},
    {"content_scale", pyglfwMonitor_GetContentScale, NULL,                       "the content scale",                    NULL},
    {"video_mode",    pyglfwMonitor_GetVideoMode,    NULL,                       "the current video mode",               NULL},
    {"video_modes",   pyglfwMonitor_GetVideoModes,   NULL,                       "every video mode",                     NULL},
    {"gamma_ramp",    pyglfwMonitor_GetGammaRamp,    pyglfwMonitor_SetGammaRamp, "(red, green, blue) tuples of 16-bit levels", NULL},
    {NULL},
};

static PyMethodDef pyglfwMonitor_Methods[] = {
    {"set_gamma", pyglfwMonitor_SetGamma, METH_O, "set_gamma(gamma): a ramp from the exponent"},
    {NULL},
};

static PyType_Slot pyglfwMonitor_Slots[] = {
    {Py_tp_dealloc, pyglfw_Free},
    {Py_tp_repr,    pyglfwMonitor_Repr},
    {Py_tp_getset,  pyglfwMonitor_GetSet},
    {Py_tp_methods, pyglfwMonitor_Methods},
    {Py_tp_doc,     "A monitor; from get_monitors(), get_primary_monitor(), Window.monitor."},
    {0, NULL},
};

static PyType_Spec pyglfwMonitor_Spec = {
    .name      = "jora.glfw.Monitor",
    .basicsize = sizeof(pyglfwMonitor),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyglfwMonitor_Slots,
};

static PyStructSequence_Field pyglfwVideoMode_Fields[] = {
    {"width",        "pixels"},
    {"height",       "pixels"},
    {"red_bits",     NULL},
    {"green_bits",   NULL},
    {"blue_bits",    NULL},
    {"refresh_rate", "Hz"},
    {NULL},
};

static PyStructSequence_Desc pyglfwVideoMode_Desc = {
    "jora.glfw.VideoMode", "A video mode, as GLFWvidmode.", pyglfwVideoMode_Fields, 6,
};

// functions ------------------------------------------------------------------------------------

static PyObject* pyglfw_GetMonitors(PyObject* module, PyObject* unused) {
    int           count    = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    if (pyglfw_Check() < 0)
        return NULL;
    PyObject* result = PyTuple_New(monitors ? count : 0);
    for (int i = 0; result && monitors && i < count; ++i) {
        PyObject* monitor = pyglfwMonitor_From(monitors[i]);
        if (!monitor)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, monitor);
    }
    return result;
}

static PyObject* pyglfw_GetPrimaryMonitor(PyObject* module, PyObject* unused) {
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    return pyglfw_Check() < 0 ? NULL : pyglfwMonitor_From(monitor);
}

// set_monitor_callback(callable(monitor, event) | None) -> the previous one
static PyObject* pyglfw_SetMonitorCallback(PyObject* module, PyObject* callable) {
    if (callable != Py_None && !PyCallable_Check(callable)) {
        PyErr_SetString(PyExc_TypeError, "a callback is a callable or None");
        return NULL;
    }
    PyObject* previous     = pyglfw_MonitorCallback;
    pyglfw_MonitorCallback = callable != Py_None ? Py_NewRef(callable) : NULL;
    return previous ? previous : Py_NewRef(Py_None);
}

PyMethodDef pyglfw_MonitorFunctions[] = {
    {"get_monitors",         pyglfw_GetMonitors,        METH_NOARGS, "get_monitors() -> tuple of Monitor, the primary first"},
    {"get_primary_monitor",  pyglfw_GetPrimaryMonitor,  METH_NOARGS, "get_primary_monitor() -> Monitor | None"},
    {"set_monitor_callback", pyglfw_SetMonitorCallback, METH_O,      "set_monitor_callback(callable(monitor, event) | None) -> previous"},
    {NULL},
};

int pyglfwMonitor_Define(PyObject* module) {
    if (!pyglfwMonitor_Type)
        pyglfwMonitor_Type = (PyTypeObject*)PyType_FromSpec(&pyglfwMonitor_Spec);
    if (!pyglfwVideoMode_Type)
        pyglfwVideoMode_Type = PyStructSequence_NewType(&pyglfwVideoMode_Desc);
    if (!pyglfwMonitor_Type || !pyglfwVideoMode_Type)
        return -1;
    if (PyModule_AddObjectRef(module, "Monitor", (PyObject*)pyglfwMonitor_Type) < 0 ||
        PyModule_AddObjectRef(module, "VideoMode", (PyObject*)pyglfwVideoMode_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyglfw_MonitorFunctions);
}
