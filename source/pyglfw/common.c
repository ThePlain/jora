#include <common.h>

const joraMathAPI* pyglfw_Math  = NULL;
PyObject*          pyglfw_Error = NULL;

// The last GLFW error not yet raised, and the first callback exception not yet raised.
static int       pyglfw_ErrorCode = 0;
static char      pyglfw_ErrorText[1024];
static PyObject* pyglfw_Pending = NULL;

void pyglfw_OnError(int code, const char* description) {
    if (pyglfw_ErrorCode)                                   // the first one wins, as glfwGetError
        return;
    pyglfw_ErrorCode = code;
    snprintf(pyglfw_ErrorText, sizeof(pyglfw_ErrorText), "%s", description ? description : "");
}

// -1 with an exception set when a callback raised or GLFW reported an error since the last check.
int pyglfw_Check(void) {
    if (pyglfw_Pending) {
        PyObject* pending = pyglfw_Pending;
        pyglfw_Pending    = NULL;
        pyglfw_ErrorCode  = 0;
        PyErr_SetRaisedException(pending);
        return -1;
    }
    if (!pyglfw_ErrorCode)
        return 0;
    PyObject* error = PyObject_CallFunction(pyglfw_Error, "s", pyglfw_ErrorText);
    if (error) {
        PyObject* code = PyLong_FromLong(pyglfw_ErrorCode);
        if (code)
            PyObject_SetAttrString(error, "code", code);
        Py_XDECREF(code);
        PyErr_SetObject(pyglfw_Error, error);
        Py_DECREF(error);
    }
    pyglfw_ErrorCode = 0;
    return -1;
}

// None, or the error the last GLFW calls left.
PyObject* pyglfw_Done(void) {
    if (pyglfw_Check() < 0)
        return NULL;
    Py_RETURN_NONE;
}

// After a callback failed: keep its exception for the wrapper to raise.
void pyglfw_Defer(PyObject* callable) {
    if (!pyglfw_Pending)
        pyglfw_Pending = PyErr_GetRaisedException();
    else
        PyErr_WriteUnraisable(callable);
}

// callable(*args) from inside a GLFW callback (GIL held): a failure is kept for later. Steals args.
void pyglfw_Invoke(PyObject* callable, PyObject* args) {
    if (!args) {
        pyglfw_Defer(callable);
        return;
    }
    PyObject* result = PyObject_Call(callable, args, NULL);
    Py_DECREF(args);
    if (!result)
        pyglfw_Defer(callable);
    Py_XDECREF(result);
}

PyObject* pyglfw_IVec2(int x, int y) {
    int64_t v[2] = {x, y};
    return pyglfw_Math->make_ints(pyglfw_Math->i32vec2, 2, v);
}

PyObject* pyglfw_IVec4(int x, int y, int z, int w) {
    int64_t v[4] = {x, y, z, w};
    return pyglfw_Math->make_ints(pyglfw_Math->i32vec4, 4, v);
}

PyObject* pyglfw_IRect(int x, int y, int w, int h) {
    int64_t v[4] = {x, y, w, h};
    return pyglfw_Math->make_ints(pyglfw_Math->i32rect, 4, v);
}

PyObject* pyglfw_FVec2(double x, double y) {
    double v[2] = {x, y};
    return pyglfw_Math->make_floats(pyglfw_Math->f32vec2, 2, v);
}

// Two ints from an i32vec2 or any sequence of two ints.
int pyglfw_Pair(PyObject* value, int* a, int* b) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    if (Py_IS_TYPE(value, pyglfw_Math->i32vec2)) {
        *a = pyglfw_Math->ints(value)[0];
        *b = pyglfw_Math->ints(value)[1];
        return 0;
    }
    if (PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 2) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "expected two ints");
        return -1;
    }
    int out[2];
    for (int i = 0; i < 2; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = jora_Int(item, &out[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    *a = out[0];
    *b = out[1];
    return 0;
}

// An image as GLFW takes it: (width, height, pixels), pixels any bytes-like of width * height RGBA8.
// The caller releases `pixels` once GLFW is done with the image.
int pyglfw_Image(PyObject* value, GLFWimage* image, Py_buffer* pixels) {
    int       width = 0, height = 0;
    PyObject* data  = NULL;
    if (!PyTuple_Check(value) || PyTuple_Size(value) != 3) {
        PyErr_SetString(PyExc_TypeError, "an image is (width, height, pixels)");
        return -1;
    }
    if (jora_Int(PyTuple_GetItem(value, 0), &width) < 0 || jora_Int(PyTuple_GetItem(value, 1), &height) < 0)
        return -1;
    data = PyTuple_GetItem(value, 2);
    if (width <= 0 || height <= 0) {
        PyErr_SetString(PyExc_ValueError, "an image needs a positive size");
        return -1;
    }
    if (PyObject_GetBuffer(data, pixels, PyBUF_SIMPLE) < 0)
        return -1;
    if (pixels->len != (Py_ssize_t)width * height * 4) {
        PyErr_Format(PyExc_ValueError, "a %dx%d RGBA8 image takes %lld bytes, got %zd", width, height,
                     (long long)width * height * 4, pixels->len);
        PyBuffer_Release(pixels);
        return -1;
    }
    image->width  = width;
    image->height = height;
    image->pixels = (unsigned char*)pixels->buf;
    return 0;
}

void pyglfw_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}
