#include <ints.h>

static const Py_ssize_t pymath_Shapes[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const Py_ssize_t pymath_Stride     = sizeof(float);

float* pymath_Values(PyObject* self) {
    return (float*)((char*)self + offsetof(pymathFloats, v));
}

PyObject* pymath_Make(PyTypeObject* type, int n, const double* values) {
    PyObject* self = PyType_GenericAlloc(type, 0);
    if (!self)
        return NULL;
    for (int i = 0; i < n; ++i)
        pymath_Values(self)[i] = (float)values[i];
    return self;
}

void pymath_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// "name(a, b, ...)", each value with `precision` decimals.
PyObject* pymath_Repr(PyObject* self, int n, int precision) {
    PyObject* name = PyType_GetName(Py_TYPE(self));
    if (!name)
        return NULL;
    char text[16 * 32];
    int  length = 0;
    for (int i = 0; i < n; ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, "%s%.*f", i ? ", " : "", precision, (double)pymath_Values(self)[i]);
    PyObject* result = PyUnicode_FromFormat("%U(%s)", name, text);
    Py_DECREF(name);
    return result;
}

PyObject* pymath_Item(PyObject* self, Py_ssize_t index, int n) {
    if (index < 0 || index >= n) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(pymath_Values(self)[index]);
}

int pymath_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value, int n) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= n) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    pymath_Values(self)[index] = (float)number;
    return 0;
}

double pymath_Length(PyObject* self, int n) {
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
        sum += (double)pymath_Values(self)[i] * pymath_Values(self)[i];
    return sqrt(sum);
}

// self / |self|; ValueError for a zero vector.
PyObject* pymath_Normalized(PyObject* self, int n) {
    double length = pymath_Length(self, n);
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return NULL;
    }
    double out[16];
    for (int i = 0; i < n; ++i)
        out[i] = pymath_Values(self)[i] / length;
    return pymath_Make(Py_TYPE(self), n, out);
}

// type.dot(a, b), both of `type`.
PyObject* pymath_Dot(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], type) < 0 ||
        jora_Instance("dot", 2, args[1], type) < 0)
        return NULL;
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
        sum += (double)pymath_Values(args[0])[i] * pymath_Values(args[1])[i];
    return PyFloat_FromDouble(sum);
}

// type.lerp(a, b, t): a + (b - a) * t, both of `type`.
PyObject* pymath_Lerp(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], type) < 0 ||
        jora_Instance("lerp", 2, args[1], type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    const float* a = pymath_Values(args[0]);
    const float* b = pymath_Values(args[1]);
    double       out[16];
    for (int i = 0; i < n; ++i)
        out[i] = a[i] + ((double)b[i] - a[i]) * t;
    return pymath_Make(type, n, out);
}

PyObject* pymath_Extreme(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n, int high) {
    const char* name = high ? "max" : "min";
    if (jora_Positional(name, nargs, 2, 2) < 0 || jora_Instance(name, 1, args[0], type) < 0 ||
        jora_Instance(name, 2, args[1], type) < 0)
        return NULL;
    const float* a = pymath_Values(args[0]);
    const float* b = pymath_Values(args[1]);
    double       out[16];
    for (int i = 0; i < n; ++i)
        out[i] = (high ? a[i] > b[i] : a[i] < b[i]) ? a[i] : b[i];
    return pymath_Make(type, n, out);
}

PyObject* pymath_Clamp(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n) {
    if (jora_Positional("clamp", nargs, 3, 3) < 0 || jora_Instance("clamp", 1, args[0], type) < 0 ||
        jora_Instance("clamp", 2, args[1], type) < 0 || jora_Instance("clamp", 3, args[2], type) < 0)
        return NULL;
    const float* v  = pymath_Values(args[0]);
    const float* lo = pymath_Values(args[1]);
    const float* hi = pymath_Values(args[2]);
    double       out[16];
    for (int i = 0; i < n; ++i)
        out[i] = v[i] < lo[i] ? lo[i] : v[i] > hi[i] ? hi[i] : v[i];
    return pymath_Make(type, n, out);
}

int pymath_GetBuffer(PyObject* self, Py_buffer* view, int flags, int n) {
    view->obj        = Py_NewRef(self);
    view->buf        = pymath_Values(self);
    view->len        = (Py_ssize_t)n * (Py_ssize_t)sizeof(float);
    view->readonly   = 0;
    view->itemsize   = sizeof(float);
    view->format     = (flags & PyBUF_FORMAT) ? "f" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)&pymath_Shapes[n] : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymath_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

// Equal by value; a twin compares by value too (f32vec2(1, 2) == i32vec2(1, 2), as 1 == 1.0).
PyObject* pymath_Compare(PyObject* self, PyObject* other, int op, PyTypeObject* type, PyTypeObject* twin, int n) {
    bool same_type = Py_IS_TYPE(other, type);
    if ((op != Py_EQ && op != Py_NE) || (!same_type && !(twin && Py_IS_TYPE(other, twin))))
        Py_RETURN_NOTIMPLEMENTED;
    bool same = true;
    for (int i = 0; i < n && same; ++i)
        same = pymath_Values(self)[i] == (same_type ? (double)pymath_Values(other)[i] : (double)pymath_Ints(other)[i]);
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// An operand as doubles: 2 for a vector of `type` or its int `twin`, 1 for a number (broadcast),
// 0 for anything else, -1 on an error.
static int pymath_Operand(PyObject* value, PyTypeObject* type, PyTypeObject* twin, int n, double* out) {
    if (Py_IS_TYPE(value, type)) {
        for (int i = 0; i < n; ++i)
            out[i] = pymath_Values(value)[i];
        return 2;
    }
    if (twin && Py_IS_TYPE(value, twin)) {
        for (int i = 0; i < n; ++i)
            out[i] = pymath_Ints(value)[i];
        return 2;
    }
    if (PyFloat_Check(value) || PyLong_Check(value)) {
        double number = PyFloat_AsDouble(value);
        if (number == -1.0 && PyErr_Occurred())
            return -1;
        for (int i = 0; i < n; ++i)
            out[i] = number;
        return 1;
    }
    return 0;
}

// Component-wise left op right into `result` (op: + - * /, f for //, %); one side must be a vector.
// 1 when computed, 0 when the operands are not ours (NotImplemented), -1 on an error.
static int pymath_Compute(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n,
                          double* result) {
    double a[16], b[16];
    int    l = pymath_Operand(left, type, twin, n, a);
    int    r = l > 0 ? pymath_Operand(right, type, twin, n, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    if (!l || !r || (l != 2 && r != 2))
        return 0;
    for (int i = 0; i < n; ++i) {
        if ((op == '/' || op == 'f' || op == '%') && b[i] == 0.0) {
            PyErr_SetString(PyExc_ZeroDivisionError, op == '%' ? "float modulo by zero" : "float division by zero");
            return -1;
        }
        switch (op) {
            case '+': result[i] = a[i] + b[i]; break;
            case '-': result[i] = a[i] - b[i]; break;
            case '*': result[i] = a[i] * b[i]; break;
            case '/': result[i] = a[i] / b[i]; break;
            case 'f': result[i] = floor(a[i] / b[i]); break;
            case '%': {
                double m = fmod(a[i], b[i]);
                result[i] = m != 0.0 && ((m < 0.0) != (b[i] < 0.0)) ? m + b[i] : m;
                break;
            }
        }
    }
    return 1;
}

// left op right as `type`: either side may be a number or a vector of `type` or of its int twin.
PyObject* pymath_Binary(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n) {
    double result[16];
    int    done = pymath_Compute(left, right, op, type, twin, n, result);
    if (done < 0)
        return NULL;
    if (!done)
        Py_RETURN_NOTIMPLEMENTED;
    return pymath_Make(type, n, result);
}

// left op= right: the value changes in place, every reference to it sees the change. Nothing is
// written unless the whole result is computed.
PyObject* pymath_InPlace(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n) {
    double result[16];
    int    done = Py_IS_TYPE(left, type) ? pymath_Compute(left, right, op, type, twin, n, result) : 0;
    if (done < 0)
        return NULL;
    if (!done)
        Py_RETURN_NOTIMPLEMENTED;
    for (int i = 0; i < n; ++i)
        pymath_Values(left)[i] = (float)result[i];
    return Py_NewRef(left);
}

// -v, +v (a copy), abs(v): component-wise.
PyObject* pymath_Unary(PyObject* self, char op, int n) {
    double result[16];
    for (int i = 0; i < n; ++i) {
        double value = pymath_Values(self)[i];
        result[i]    = op == '-' ? -value : op == 'a' ? fabs(value) : value;
    }
    return pymath_Make(Py_TYPE(self), n, result);
}

// `n` floats from a value of `type` or a sequence of `n` numbers.
int pymath_Assign(PyObject* value, PyTypeObject* type, int n, float* out) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    if (Py_IS_TYPE(value, type)) {
        memmove(out, pymath_Values(value), (size_t)n * sizeof(float));
        return 0;
    }
    if (PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != n) {
        if (!PyErr_Occurred())
            PyErr_Format(PyExc_TypeError, "expected %d numbers", n);
        return -1;
    }
    float values[16];
    for (int i = 0; i < n; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        double number = PyFloat_AsDouble(item);
        Py_DECREF(item);
        if (number == -1.0 && PyErr_Occurred())
            return -1;
        values[i] = (float)number;
    }
    memcpy(out, values, (size_t)n * sizeof(float));
    return 0;
}
