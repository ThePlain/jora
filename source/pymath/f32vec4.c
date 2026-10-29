#include <f32vec4.h>
#include <f64vec4.h>
#include <i32vec4.h>
#include <f32vec2.h>
#include <args.h>

PyTypeObject* pymathF32Vec4_Type = NULL;

PyObject* pymathF32Vec4_Make(double x, double y, double z, double w) {
    pymathF32Vec4* self = (pymathF32Vec4*)PyType_GenericAlloc(pymathF32Vec4_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (float)x;
    self->v[1] = (float)y;
    self->v[2] = (float)z;
    self->v[3] = (float)w;
    return (PyObject*)self;
}

static void pymathF32Vec4_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// f32vec4(x=0, y=0, z=0, w=0), or f32vec4(v): v another precision's vector of 4 (f64vec4, i32vec4).
static PyObject* pymathF32Vec4_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", "w", NULL};
    if (PyTuple_Size(args) == 1 && (!kwgs || PyDict_Size(kwgs) == 0)) {
        PyObject* from = PyTuple_GetItem(args, 0);
        if (Py_IS_TYPE(from, pymathF64Vec4_Type)) {
            const double* o = ((pymathF64Vec4*)from)->v;
            return pymathF32Vec4_Make(o[0], o[1], o[2], o[3]);
        }
        if (Py_IS_TYPE(from, pymathI32Vec4_Type)) {
            const int32_t* o = ((pymathI32Vec4*)from)->v;
            return pymathF32Vec4_Make(o[0], o[1], o[2], o[3]);
        }
    }
    double x = 0.0, y = 0.0, z = 0.0, w = 0.0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32vec4", keywords, &x, &y, &z, &w))
        return NULL;
    return pymathF32Vec4_Make(x, y, z, w);
}

static PyObject* pymathF32Vec4_Repr(PyObject* self) {
    const float* v = ((pymathF32Vec4*)self)->v;
    char text[128];
    snprintf(text, sizeof(text), "%.3f, %.3f, %.3f, %.3f", (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
    return PyUnicode_FromFormat("f32vec4(%s)", text);
}

static Py_ssize_t pymathF32Vec4_Length(PyObject* self) {
    return 4;
}

static PyObject* pymathF32Vec4_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF32Vec4*)self)->v[index]);
}

static int pymathF32Vec4_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    ((pymathF32Vec4*)self)->v[index] = (float)number;
    return 0;
}

static const Py_ssize_t pymathF32Vec4_Shape[1] = {4};
static const Py_ssize_t pymathF32Vec4_Stride   = sizeof(float);

static int pymathF32Vec4_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF32Vec4*)self)->v;
    view->len        = sizeof(((pymathF32Vec4*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(float);
    view->format     = (flags & PyBUF_FORMAT) ? "f" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF32Vec4_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF32Vec4_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF32Vec4_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

// Equal by value, to its own type and to the int twin (as 1 == 1.0).
PyObject* pymathF32Vec4_Compare(PyObject* self, PyObject* other, int op) {
    if (op != Py_EQ && op != Py_NE)
        Py_RETURN_NOTIMPLEMENTED;
    const float* a = ((pymathF32Vec4*)self)->v;
    bool same;
    if (Py_IS_TYPE(other, pymathF32Vec4_Type)) {
        const float* b = ((pymathF32Vec4*)other)->v;
        same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    } else if (Py_IS_TYPE(other, pymathI32Vec4_Type)) {
        const int32_t* b = ((pymathI32Vec4*)other)->v;
        same = a[0] == (double)b[0] && a[1] == (double)b[1] && a[2] == (double)b[2] && a[3] == (double)b[3];
    } else {
        Py_RETURN_NOTIMPLEMENTED;
    }
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// An operand as 4 doubles: 2 a vector (its own type or the int twin), 1 a number (to every component),
// 0 anything else, -1 an error.
static int pymathF32Vec4_Operand(PyObject* value, double* out) {
    if (Py_IS_TYPE(value, pymathF32Vec4_Type)) {
        const float* v = ((pymathF32Vec4*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        out[2] = v[2];
        out[3] = v[3];
        return 2;
    }
    if (Py_IS_TYPE(value, pymathI32Vec4_Type)) {
        const int32_t* v = ((pymathI32Vec4*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        out[2] = v[2];
        out[3] = v[3];
        return 2;
    }
    if (PyFloat_Check(value) || PyLong_Check(value)) {
        double number = PyFloat_AsDouble(value);
        if (number == -1.0 && PyErr_Occurred())
            return -1;
        out[0] = out[1] = out[2] = out[3] = number;
        return 1;
    }
    return 0;
}

// Both operands, a vector on at least one side: 1, 0 when they are not ours (NotImplemented), -1 an error.
static int pymathF32Vec4_Pair(PyObject* left, PyObject* right, double* a, double* b) {
    int l = pymathF32Vec4_Operand(left, a);
    int r = l > 0 ? pymathF32Vec4_Operand(right, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    return l && r && (l == 2 || r == 2);
}

static int pymathF32Vec4_NonZero(const double* b) {
    if (b[0] == 0.0 || b[1] == 0.0 || b[2] == 0.0 || b[3] == 0.0) {
        PyErr_SetString(PyExc_ZeroDivisionError, "float division by zero");
        return -1;
    }
    return 0;
}

// Python's float modulo: the sign of the divisor.
static double pymathF32Vec4_Modulo(double a, double b) {
    double m = fmod(a, b);
    return m != 0.0 && ((m < 0.0) != (b < 0.0)) ? m + b : m;
}

PyObject* pymathF32Vec4_Add(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF32Vec4_Make(a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]);
}

PyObject* pymathF32Vec4_Sub(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF32Vec4_Make(a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]);
}

PyObject* pymathF32Vec4_Mul(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF32Vec4_Make(a[0] * b[0], a[1] * b[1], a[2] * b[2], a[3] * b[3]);
}

PyObject* pymathF32Vec4_Div(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    return pymathF32Vec4_Make(a[0] / b[0], a[1] / b[1], a[2] / b[2], a[3] / b[3]);
}

PyObject* pymathF32Vec4_FloorDiv(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    return pymathF32Vec4_Make(floor(a[0] / b[0]), floor(a[1] / b[1]), floor(a[2] / b[2]), floor(a[3] / b[3]));
}

PyObject* pymathF32Vec4_Mod(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = pymathF32Vec4_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    return pymathF32Vec4_Make(pymathF32Vec4_Modulo(a[0], b[0]), pymathF32Vec4_Modulo(a[1], b[1]), pymathF32Vec4_Modulo(a[2], b[2]), pymathF32Vec4_Modulo(a[3], b[3]));
}

// In place: every reference sees the change; nothing is written unless the whole result is.
static PyObject* pymathF32Vec4_IAdd(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(a[0] + b[0]);
    v[1] = (float)(a[1] + b[1]);
    v[2] = (float)(a[2] + b[2]);
    v[3] = (float)(a[3] + b[3]);
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_ISub(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(a[0] - b[0]);
    v[1] = (float)(a[1] - b[1]);
    v[2] = (float)(a[2] - b[2]);
    v[3] = (float)(a[3] - b[3]);
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_IMul(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(a[0] * b[0]);
    v[1] = (float)(a[1] * b[1]);
    v[2] = (float)(a[2] * b[2]);
    v[3] = (float)(a[3] * b[3]);
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_IDiv(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(a[0] / b[0]);
    v[1] = (float)(a[1] / b[1]);
    v[2] = (float)(a[2] / b[2]);
    v[3] = (float)(a[3] / b[3]);
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_IFloorDiv(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(floor(a[0] / b[0]));
    v[1] = (float)(floor(a[1] / b[1]));
    v[2] = (float)(floor(a[2] / b[2]));
    v[3] = (float)(floor(a[3] / b[3]));
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_IMod(PyObject* left, PyObject* right) {
    double a[4], b[4];
    int    done = Py_IS_TYPE(left, pymathF32Vec4_Type) ? pymathF32Vec4_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF32Vec4_NonZero(b) < 0)
        return NULL;
    float* v = ((pymathF32Vec4*)left)->v;
    v[0] = (float)(pymathF32Vec4_Modulo(a[0], b[0]));
    v[1] = (float)(pymathF32Vec4_Modulo(a[1], b[1]));
    v[2] = (float)(pymathF32Vec4_Modulo(a[2], b[2]));
    v[3] = (float)(pymathF32Vec4_Modulo(a[3], b[3]));
    return Py_NewRef(left);
}

static PyObject* pymathF32Vec4_Neg(PyObject* self) {
    const float* v = ((pymathF32Vec4*)self)->v;
    return pymathF32Vec4_Make(-v[0], -v[1], -v[2], -v[3]);
}

// +v: a copy.
static PyObject* pymathF32Vec4_Pos(PyObject* self) {
    const float* v = ((pymathF32Vec4*)self)->v;
    return pymathF32Vec4_Make(v[0], v[1], v[2], v[3]);
}

static PyObject* pymathF32Vec4_Abs(PyObject* self) {
    const float* v = ((pymathF32Vec4*)self)->v;
    return pymathF32Vec4_Make(fabs(v[0]), fabs(v[1]), fabs(v[2]), fabs(v[3]));
}

static PyObject* pymathF32Vec4_Copy(PyObject* self, PyObject* unused) {
    return pymathF32Vec4_Pos(self);
}

static double pymathF32Vec4_Norm(const float* v) {
    return sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2] + (double)v[3] * v[3]);
}

static PyObject* pymathF32Vec4_GetLength(PyObject* self, void* closure) {
    return PyFloat_FromDouble(pymathF32Vec4_Norm(((pymathF32Vec4*)self)->v));
}

// self / |self|; ValueError for a zero vector.
static PyObject* pymathF32Vec4_Normalized(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Vec4*)self)->v;
    double length = pymathF32Vec4_Norm(v);
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return NULL;
    }
    return pymathF32Vec4_Make(v[0] / length, v[1] / length, v[2] / length, v[3] / length);
}

static PyObject* pymathF32Vec4_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathF32Vec4_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathF32Vec4_Type) < 0)
        return NULL;
    const float* a = ((pymathF32Vec4*)args[0])->v;
    const float* b = ((pymathF32Vec4*)args[1])->v;
    return PyFloat_FromDouble((double)a[0] * b[0] + (double)a[1] * b[1] + (double)a[2] * b[2] + (double)a[3] * b[3]);
}

// a + (b - a) * t
static PyObject* pymathF32Vec4_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], pymathF32Vec4_Type) < 0 ||
        jora_Instance("lerp", 2, args[1], pymathF32Vec4_Type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    const float* a = ((pymathF32Vec4*)args[0])->v;
    const float* b = ((pymathF32Vec4*)args[1])->v;
    return pymathF32Vec4_Make(a[0] + ((double)b[0] - a[0]) * t, a[1] + ((double)b[1] - a[1]) * t, a[2] + ((double)b[2] - a[2]) * t, a[3] + ((double)b[3] - a[3]) * t);
}

static PyObject* pymathF32Vec4_Min(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("min", nargs, 2, 2) < 0 || jora_Instance("min", 1, args[0], pymathF32Vec4_Type) < 0 ||
        jora_Instance("min", 2, args[1], pymathF32Vec4_Type) < 0)
        return NULL;
    const float* a = ((pymathF32Vec4*)args[0])->v;
    const float* b = ((pymathF32Vec4*)args[1])->v;
    return pymathF32Vec4_Make(a[0] < b[0] ? a[0] : b[0], a[1] < b[1] ? a[1] : b[1], a[2] < b[2] ? a[2] : b[2], a[3] < b[3] ? a[3] : b[3]);
}

static PyObject* pymathF32Vec4_Max(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("max", nargs, 2, 2) < 0 || jora_Instance("max", 1, args[0], pymathF32Vec4_Type) < 0 ||
        jora_Instance("max", 2, args[1], pymathF32Vec4_Type) < 0)
        return NULL;
    const float* a = ((pymathF32Vec4*)args[0])->v;
    const float* b = ((pymathF32Vec4*)args[1])->v;
    return pymathF32Vec4_Make(a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1], a[2] > b[2] ? a[2] : b[2], a[3] > b[3] ? a[3] : b[3]);
}

// Each component between lo and hi.
static PyObject* pymathF32Vec4_Clamp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("clamp", nargs, 3, 3) < 0 || jora_Instance("clamp", 1, args[0], pymathF32Vec4_Type) < 0 ||
        jora_Instance("clamp", 2, args[1], pymathF32Vec4_Type) < 0 || jora_Instance("clamp", 3, args[2], pymathF32Vec4_Type) < 0)
        return NULL;
    const float* v  = ((pymathF32Vec4*)args[0])->v;
    const float* lo = ((pymathF32Vec4*)args[1])->v;
    const float* hi = ((pymathF32Vec4*)args[2])->v;
    return pymathF32Vec4_Make(v[0] < lo[0] ? lo[0] : v[0] > hi[0] ? hi[0] : v[0], v[1] < lo[1] ? lo[1] : v[1] > hi[1] ? hi[1] : v[1], v[2] < lo[2] ? lo[2] : v[2] > hi[2] ? hi[2] : v[2], v[3] < lo[3] ? lo[3] : v[3] > hi[3] ? hi[3] : v[3]);
}

// (type, (x, y, ...)): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF32Vec4_Reduce(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Vec4*)self)->v;
    return Py_BuildValue("O(dddd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
}

// (x, y) as a f32vec2.
static PyObject* pymathF32Vec4_GetXY(PyObject* self, void* closure) {
    const float* v = ((pymathF32Vec4*)self)->v;
    return pymathF32Vec2_Make(v[0], v[1]);
}

static PyMemberDef pymathF32Vec4_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathF32Vec4, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathF32Vec4, v[1]), 0, NULL},
    {"z", Py_T_FLOAT, offsetof(pymathF32Vec4, v[2]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathF32Vec4, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathF32Vec4_GetSet[] = {
    {"xy", pymathF32Vec4_GetXY, NULL, "(x, y) as a f32vec2", NULL},
    {"length", pymathF32Vec4_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathF32Vec4_Methods[] = {
    {"copy",       pymathF32Vec4_Copy,       METH_NOARGS, "copy()"},
    {"normalized", pymathF32Vec4_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",   (PyCFunction)(void (*)(void))pymathF32Vec4_Dot,   METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"lerp",  (PyCFunction)(void (*)(void))pymathF32Vec4_Lerp,  METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"min",   (PyCFunction)(void (*)(void))pymathF32Vec4_Min,   METH_FASTCALL | METH_STATIC, "min(a, b): component-wise"},
    {"max",   (PyCFunction)(void (*)(void))pymathF32Vec4_Max,   METH_FASTCALL | METH_STATIC, "max(a, b): component-wise"},
    {"clamp", (PyCFunction)(void (*)(void))pymathF32Vec4_Clamp, METH_FASTCALL | METH_STATIC, "clamp(v, lo, hi): component-wise"},
    {"__reduce__", pymathF32Vec4_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {NULL},
};

static PyType_Slot pymathF32Vec4_Slots[] = {
    {Py_tp_new,                  pymathF32Vec4_New},
    {Py_tp_repr,                 pymathF32Vec4_Repr},
    {Py_tp_dealloc,              pymathF32Vec4_Free},
    {Py_tp_richcompare,          pymathF32Vec4_Compare},
    {Py_tp_members,              pymathF32Vec4_Members},
    {Py_tp_getset,               pymathF32Vec4_GetSet},
    {Py_tp_methods,              pymathF32Vec4_Methods},
    {Py_sq_length,               pymathF32Vec4_Length},
    {Py_sq_item,                 pymathF32Vec4_Item},
    {Py_sq_ass_item,             pymathF32Vec4_AssignItem},
    {Py_bf_getbuffer,            pymathF32Vec4_GetBuffer},
    {Py_bf_releasebuffer,        pymathF32Vec4_ReleaseBuffer},
    {Py_nb_add,                  pymathF32Vec4_Add},
    {Py_nb_subtract,             pymathF32Vec4_Sub},
    {Py_nb_multiply,             pymathF32Vec4_Mul},
    {Py_nb_true_divide,          pymathF32Vec4_Div},
    {Py_nb_floor_divide,         pymathF32Vec4_FloorDiv},
    {Py_nb_remainder,            pymathF32Vec4_Mod},
    {Py_nb_inplace_add,          pymathF32Vec4_IAdd},
    {Py_nb_inplace_subtract,     pymathF32Vec4_ISub},
    {Py_nb_inplace_multiply,     pymathF32Vec4_IMul},
    {Py_nb_inplace_true_divide,  pymathF32Vec4_IDiv},
    {Py_nb_inplace_floor_divide, pymathF32Vec4_IFloorDiv},
    {Py_nb_inplace_remainder,    pymathF32Vec4_IMod},
    {Py_nb_negative,             pymathF32Vec4_Neg},
    {Py_nb_positive,             pymathF32Vec4_Pos},
    {Py_nb_absolute,             pymathF32Vec4_Abs},
    {Py_tp_doc,                  "f32vec4(x=0, y=0, z=0, w=0) or f32vec4(v)"},
    {0, NULL},
};

static PyType_Spec pymathF32Vec4_Spec = {
    .name      = "jora.math.f32vec4",
    .basicsize = sizeof(pymathF32Vec4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF32Vec4_Slots,
};

int pymathF32Vec4_Define(PyObject* module) {
    if (!pymathF32Vec4_Type)
        pymathF32Vec4_Type = (PyTypeObject*)PyType_FromSpec(&pymathF32Vec4_Spec);
    if (!pymathF32Vec4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32vec4", (PyObject*)pymathF32Vec4_Type);
}
