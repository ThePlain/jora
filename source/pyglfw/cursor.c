#include <cursor.h>

PyTypeObject* pyglfwCursor_Type = NULL;

static pyglfwCursor* pyglfwCursor_All = NULL;

#define PYGLFW_FAST (PyCFunction)(void (*)(void))

GLFWcursor* pyglfwCursor_Handle(PyObject* self) {
    GLFWcursor* handle = ((pyglfwCursor*)self)->handle;
    if (!handle)
        PyErr_SetString(PyExc_RuntimeError, "the cursor is destroyed");
    return handle;
}

static void pyglfwCursor_Unlink(pyglfwCursor* self) {
    if (self->prev)
        self->prev->next = self->next;
    else if (pyglfwCursor_All == self)
        pyglfwCursor_All = self->next;
    if (self->next)
        self->next->prev = self->prev;
    self->prev = self->next = NULL;
}

void pyglfwCursor_Forget(void) {
    for (pyglfwCursor* cursor = pyglfwCursor_All; cursor; cursor = cursor->next)
        cursor->handle = NULL;
}

static PyObject* pyglfwCursor_Wrap(GLFWcursor* handle) {
    if (pyglfw_Check() < 0 || !handle) {
        if (!PyErr_Occurred())
            PyErr_SetString(pyglfw_Error, "unable to create the cursor");
        if (handle)
            glfwDestroyCursor(handle);
        return NULL;
    }
    pyglfwCursor* self = (pyglfwCursor*)PyType_GenericAlloc(pyglfwCursor_Type, 0);
    if (!self) {
        glfwDestroyCursor(handle);
        return NULL;
    }
    self->handle = handle;
    self->next   = pyglfwCursor_All;
    if (pyglfwCursor_All)
        pyglfwCursor_All->prev = self;
    pyglfwCursor_All = self;
    return (PyObject*)self;
}

static PyObject* pyglfwCursor_Destroy(PyObject* self, PyObject* unused) {
    pyglfwCursor* cursor = (pyglfwCursor*)self;
    if (cursor->handle)
        glfwDestroyCursor(cursor->handle);
    cursor->handle = NULL;
    return pyglfw_Done();
}

static void pyglfwCursor_Del(PyObject* self) {
    PyObject* raised = PyErr_GetRaisedException();
    pyglfwCursor_Unlink((pyglfwCursor*)self);
    PyObject* done = pyglfwCursor_Destroy(self, NULL);
    if (!done)
        PyErr_WriteUnraisable(NULL);
    Py_XDECREF(done);
    PyErr_SetRaisedException(raised);
    pyglfw_Free(self);
}

static PyObject* pyglfwCursor_Repr(PyObject* self) {
    return PyUnicode_FromString(((pyglfwCursor*)self)->handle ? "Cursor()" : "Cursor(destroyed)");
}

// create_cursor(image, xhot=0, yhot=0): image as (width, height, RGBA8 pixels)
static PyObject* pyglfw_CreateCursor(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int       hot[2] = {0, 0};
    GLFWimage image;
    Py_buffer pixels;
    if (jora_Positional("create_cursor", nargs, 1, 3) < 0 || (nargs > 1 && jora_Int(args[1], &hot[0]) < 0) ||
        (nargs > 2 && jora_Int(args[2], &hot[1]) < 0) || pyglfw_Image(args[0], &image, &pixels) < 0)
        return NULL;
    GLFWcursor* handle = glfwCreateCursor(&image, hot[0], hot[1]);
    PyBuffer_Release(&pixels);
    return pyglfwCursor_Wrap(handle);
}

static PyObject* pyglfw_CreateStandardCursor(PyObject* module, PyObject* argument) {
    int shape = 0;
    if (jora_Int(argument, &shape) < 0)
        return NULL;
    return pyglfwCursor_Wrap(glfwCreateStandardCursor(shape));
}

PyMethodDef pyglfw_CursorFunctions[] = {
    {"create_cursor",          PYGLFW_FAST pyglfw_CreateCursor, METH_FASTCALL, "create_cursor(image, xhot=0, yhot=0) -> Cursor"},
    {"create_standard_cursor", pyglfw_CreateStandardCursor,     METH_O,        "create_standard_cursor(shape) -> Cursor"},
    {NULL},
};

static PyMethodDef pyglfwCursor_Methods[] = {
    {"destroy", pyglfwCursor_Destroy, METH_NOARGS, "destroy()"},
    {NULL},
};

static PyType_Slot pyglfwCursor_Slots[] = {
    {Py_tp_dealloc, pyglfwCursor_Del},
    {Py_tp_repr,    pyglfwCursor_Repr},
    {Py_tp_methods, pyglfwCursor_Methods},
    {Py_tp_doc,     "A cursor; from create_cursor() or create_standard_cursor()."},
    {0, NULL},
};

static PyType_Spec pyglfwCursor_Spec = {
    .name      = "jora.glfw.Cursor",
    .basicsize = sizeof(pyglfwCursor),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyglfwCursor_Slots,
};

int pyglfwCursor_Define(PyObject* module) {
    if (!pyglfwCursor_Type)
        pyglfwCursor_Type = (PyTypeObject*)PyType_FromSpec(&pyglfwCursor_Spec);
    if (!pyglfwCursor_Type || PyModule_AddObjectRef(module, "Cursor", (PyObject*)pyglfwCursor_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyglfw_CursorFunctions);
}
