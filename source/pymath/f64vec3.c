#include <f64vec3.h>
#include <f32vec3.h>
#include <f64vec2.h>
#include <args.h>

PyTypeObject* pymathF64Vec3_Type = NULL;

PyObject* pymathF64Vec3_Make(double x, double y, double z) {
    pymathF64Vec3* self = (pymathF64Vec3*)PyType_GenericAlloc(pymathF64Vec3_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = x;
    self->v[1] = y;
    self->v[2] = z;
    return (PyObject*)self;
}

static void pymathF64Vec3_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// f64vec3(x=0, y=0, z=0), or f64vec3(v): v another precision's vector of 3 (f32vec3).
static PyObject* pymathF64Vec3_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", NULL};
    if (PyTuple_Size(args) == 1 && (!kwgs || PyDict_Size(kwgs) == 0)) {
        PyObject* from = PyTuple_GetItem(args, 0);
        if (Py_IS_TYPE(from, pymathF32Vec3_Type)) {
            const float* o = ((pymathF32Vec3*)from)->v;
            return pymathF64Vec3_Make(o[0], o[1], o[2]);
        }
    }
    double x = 0.0, y = 0.0, z = 0.0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|ddd:f64vec3", keywords, &x, &y, &z))
        return NULL;
    return pymathF64Vec3_Make(x, y, z);
}

// Each component as Python writes a float: the shortest text that reads back the same double.
static PyObject* pymathF64Vec3_Repr(PyObject* self) {
    const double* v = ((pymathF64Vec3*)self)->v;
    char* text[3] = {NULL};
    PyObject* result = NULL;
    for (int i = 0; i < 3; ++i)
        if (!(text[i] = PyOS_double_to_string(v[i], 'r', 0, 0, NULL)))
            goto done;
    result = PyUnicode_FromFormat("f64vec3(%s, %s, %s)", text[0], text[1], text[2]);
done:
    for (int i = 0; i < 3; ++i)
        PyMem_Free(text[i]);
    return result;
}

static Py_ssize_t pymathF64Vec3_Length(PyObject* self) {
    return 3;
}

static PyObject* pymathF64Vec3_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 3) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF64Vec3*)self)->v[index]);
}

static int pymathF64Vec3_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 3) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    ((pymathF64Vec3*)self)->v[index] = number;
    return 0;
}

static const Py_ssize_t pymathF64Vec3_Shape[1] = {3};
static const Py_ssize_t pymathF64Vec3_Stride   = sizeof(double);

static int pymathF64Vec3_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF64Vec3*)self)->v;
    view->len        = sizeof(((pymathF64Vec3*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(double);
    view->format     = (flags & PyBUF_FORMAT) ? "d" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF64Vec3_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF64Vec3_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF64Vec3_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

// Equal by value, to its own type.
static PyObject* pymathF64Vec3_Compare(PyObject* self, PyObject* other, int op) {
    if (op != Py_EQ && op != Py_NE)
        Py_RETURN_NOTIMPLEMENTED;
    const double* a = ((pymathF64Vec3*)self)->v;
    bool same;
    if (Py_IS_TYPE(other, pymathF64Vec3_Type)) {
        const double* b = ((pymathF64Vec3*)other)->v;
        same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
    } else {
        Py_RETURN_NOTIMPLEMENTED;
    }
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// An operand as 3 doubles: 2 a vector, 1 a number (to every component),
// 0 anything else, -1 an error.
static int pymathF64Vec3_Operand(PyObject* value, double* out) {
    if (Py_IS_TYPE(value, pymathF64Vec3_Type)) {
        const double* v = ((pymathF64Vec3*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        out[2] = v[2];
        return 2;
    }
    if (PyFloat_Check(value) || PyLong_Check(value)) {
        double number = PyFloat_AsDouble(value);
        if (number == -1.0 && PyErr_Occurred())
            return -1;
        out[0] = out[1] = out[2] = number;
        return 1;
    }
    return 0;
}

// Both operands, a vector on at least one side: 1, 0 when they are not ours (NotImplemented), -1 an error.
static int pymathF64Vec3_Pair(PyObject* left, PyObject* right, double* a, double* b) {
    int l = pymathF64Vec3_Operand(left, a);
    int r = l > 0 ? pymathF64Vec3_Operand(right, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    return l && r && (l == 2 || r == 2);
}

static int pymathF64Vec3_NonZero(const double* b) {
    if (b[0] == 0.0 || b[1] == 0.0 || b[2] == 0.0) {
        PyErr_SetString(PyExc_ZeroDivisionError, "float division by zero");
        return -1;
    }
    return 0;
}

// Python's float modulo: the sign of the divisor.
static double pymathF64Vec3_Modulo(double a, double b) {
    double m = fmod(a, b);
    return m != 0.0 && ((m < 0.0) != (b < 0.0)) ? m + b : m;
}

static PyObject* pymathF64Vec3_Add(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec3_Make(a[0] + b[0], a[1] + b[1], a[2] + b[2]);
}

static PyObject* pymathF64Vec3_Sub(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec3_Make(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

static PyObject* pymathF64Vec3_Mul(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec3_Make(a[0] * b[0], a[1] * b[1], a[2] * b[2]);
}

static PyObject* pymathF64Vec3_Div(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec3_Make(a[0] / b[0], a[1] / b[1], a[2] / b[2]);
}

static PyObject* pymathF64Vec3_FloorDiv(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec3_Make(floor(a[0] / b[0]), floor(a[1] / b[1]), floor(a[2] / b[2]));
}

static PyObject* pymathF64Vec3_Mod(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = pymathF64Vec3_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec3_Make(pymathF64Vec3_Modulo(a[0], b[0]), pymathF64Vec3_Modulo(a[1], b[1]), pymathF64Vec3_Modulo(a[2], b[2]));
}

// In place: every reference sees the change; nothing is written unless the whole result is.
static PyObject* pymathF64Vec3_IAdd(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (a[0] + b[0]);
    v[1] = (a[1] + b[1]);
    v[2] = (a[2] + b[2]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_ISub(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (a[0] - b[0]);
    v[1] = (a[1] - b[1]);
    v[2] = (a[2] - b[2]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_IMul(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (a[0] * b[0]);
    v[1] = (a[1] * b[1]);
    v[2] = (a[2] * b[2]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_IDiv(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (a[0] / b[0]);
    v[1] = (a[1] / b[1]);
    v[2] = (a[2] / b[2]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_IFloorDiv(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (floor(a[0] / b[0]));
    v[1] = (floor(a[1] / b[1]));
    v[2] = (floor(a[2] / b[2]));
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_IMod(PyObject* left, PyObject* right) {
    double a[3], b[3];
    int    done = Py_IS_TYPE(left, pymathF64Vec3_Type) ? pymathF64Vec3_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec3_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec3*)left)->v;
    v[0] = (pymathF64Vec3_Modulo(a[0], b[0]));
    v[1] = (pymathF64Vec3_Modulo(a[1], b[1]));
    v[2] = (pymathF64Vec3_Modulo(a[2], b[2]));
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec3_Neg(PyObject* self) {
    const double* v = ((pymathF64Vec3*)self)->v;
    return pymathF64Vec3_Make(-v[0], -v[1], -v[2]);
}

// +v: a copy.
static PyObject* pymathF64Vec3_Pos(PyObject* self) {
    const double* v = ((pymathF64Vec3*)self)->v;
    return pymathF64Vec3_Make(v[0], v[1], v[2]);
}

static PyObject* pymathF64Vec3_Abs(PyObject* self) {
    const double* v = ((pymathF64Vec3*)self)->v;
    return pymathF64Vec3_Make(fabs(v[0]), fabs(v[1]), fabs(v[2]));
}

static PyObject* pymathF64Vec3_Copy(PyObject* self, PyObject* unused) {
    return pymathF64Vec3_Pos(self);
}

static double pymathF64Vec3_Norm(const double* v) {
    return sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
}

static PyObject* pymathF64Vec3_GetLength(PyObject* self, void* closure) {
    return PyFloat_FromDouble(pymathF64Vec3_Norm(((pymathF64Vec3*)self)->v));
}

// self / |self|; ValueError for a zero vector.
static PyObject* pymathF64Vec3_Normalized(PyObject* self, PyObject* unused) {
    const double* v = ((pymathF64Vec3*)self)->v;
    double length = pymathF64Vec3_Norm(v);
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return NULL;
    }
    return pymathF64Vec3_Make(v[0] / length, v[1] / length, v[2] / length);
}

static PyObject* pymathF64Vec3_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathF64Vec3_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec3*)args[0])->v;
    const double* b = ((pymathF64Vec3*)args[1])->v;
    return PyFloat_FromDouble((double)a[0] * b[0] + (double)a[1] * b[1] + (double)a[2] * b[2]);
}

// a + (b - a) * t
static PyObject* pymathF64Vec3_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("lerp", 2, args[1], pymathF64Vec3_Type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    const double* a = ((pymathF64Vec3*)args[0])->v;
    const double* b = ((pymathF64Vec3*)args[1])->v;
    return pymathF64Vec3_Make(a[0] + ((double)b[0] - a[0]) * t, a[1] + ((double)b[1] - a[1]) * t, a[2] + ((double)b[2] - a[2]) * t);
}

static PyObject* pymathF64Vec3_Min(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("min", nargs, 2, 2) < 0 || jora_Instance("min", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("min", 2, args[1], pymathF64Vec3_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec3*)args[0])->v;
    const double* b = ((pymathF64Vec3*)args[1])->v;
    return pymathF64Vec3_Make(a[0] < b[0] ? a[0] : b[0], a[1] < b[1] ? a[1] : b[1], a[2] < b[2] ? a[2] : b[2]);
}

static PyObject* pymathF64Vec3_Max(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("max", nargs, 2, 2) < 0 || jora_Instance("max", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("max", 2, args[1], pymathF64Vec3_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec3*)args[0])->v;
    const double* b = ((pymathF64Vec3*)args[1])->v;
    return pymathF64Vec3_Make(a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1], a[2] > b[2] ? a[2] : b[2]);
}

// Each component between lo and hi.
static PyObject* pymathF64Vec3_Clamp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("clamp", nargs, 3, 3) < 0 || jora_Instance("clamp", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("clamp", 2, args[1], pymathF64Vec3_Type) < 0 || jora_Instance("clamp", 3, args[2], pymathF64Vec3_Type) < 0)
        return NULL;
    const double* v  = ((pymathF64Vec3*)args[0])->v;
    const double* lo = ((pymathF64Vec3*)args[1])->v;
    const double* hi = ((pymathF64Vec3*)args[2])->v;
    return pymathF64Vec3_Make(v[0] < lo[0] ? lo[0] : v[0] > hi[0] ? hi[0] : v[0], v[1] < lo[1] ? lo[1] : v[1] > hi[1] ? hi[1] : v[1], v[2] < lo[2] ? lo[2] : v[2] > hi[2] ? hi[2] : v[2]);
}

// (type, (x, y, ...)): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF64Vec3_Reduce(PyObject* self, PyObject* unused) {
    const double* v = ((pymathF64Vec3*)self)->v;
    return Py_BuildValue("O(ddd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1], (double)v[2]);
}

// a x b: the right-handed formula (in a left-handed space it points the left-hand way).
static PyObject* pymathF64Vec3_Cross(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("cross", nargs, 2, 2) < 0 || jora_Instance("cross", 1, args[0], pymathF64Vec3_Type) < 0 ||
        jora_Instance("cross", 2, args[1], pymathF64Vec3_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec3*)args[0])->v;
    const double* b = ((pymathF64Vec3*)args[1])->v;
    return pymathF64Vec3_Make((double)a[1] * b[2] - (double)a[2] * b[1], (double)a[2] * b[0] - (double)a[0] * b[2],
                    (double)a[0] * b[1] - (double)a[1] * b[0]);
}

// (x, y) as a f64vec2.
static PyObject* pymathF64Vec3_GetXY(PyObject* self, void* closure) {
    const double* v = ((pymathF64Vec3*)self)->v;
    return pymathF64Vec2_Make(v[0], v[1]);
}

static PyMemberDef pymathF64Vec3_Members[] = {
    {"x", Py_T_DOUBLE, offsetof(pymathF64Vec3, v[0]), 0, NULL},
    {"y", Py_T_DOUBLE, offsetof(pymathF64Vec3, v[1]), 0, NULL},
    {"z", Py_T_DOUBLE, offsetof(pymathF64Vec3, v[2]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathF64Vec3_GetSet[] = {
    {"xy", pymathF64Vec3_GetXY, NULL, "(x, y) as a f64vec2", NULL},
    {"length", pymathF64Vec3_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathF64Vec3_Methods[] = {
    {"copy",       pymathF64Vec3_Copy,       METH_NOARGS, "copy()"},
    {"normalized", pymathF64Vec3_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",   (PyCFunction)(void (*)(void))pymathF64Vec3_Dot,   METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"lerp",  (PyCFunction)(void (*)(void))pymathF64Vec3_Lerp,  METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"min",   (PyCFunction)(void (*)(void))pymathF64Vec3_Min,   METH_FASTCALL | METH_STATIC, "min(a, b): component-wise"},
    {"max",   (PyCFunction)(void (*)(void))pymathF64Vec3_Max,   METH_FASTCALL | METH_STATIC, "max(a, b): component-wise"},
    {"clamp", (PyCFunction)(void (*)(void))pymathF64Vec3_Clamp, METH_FASTCALL | METH_STATIC, "clamp(v, lo, hi): component-wise"},
    {"__reduce__", pymathF64Vec3_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"cross", (PyCFunction)(void (*)(void))pymathF64Vec3_Cross, METH_FASTCALL | METH_STATIC, "cross(a, b)"},
    {NULL},
};

static PyType_Slot pymathF64Vec3_Slots[] = {
    {Py_tp_new,                  pymathF64Vec3_New},
    {Py_tp_repr,                 pymathF64Vec3_Repr},
    {Py_tp_dealloc,              pymathF64Vec3_Free},
    {Py_tp_richcompare,          pymathF64Vec3_Compare},
    {Py_tp_members,              pymathF64Vec3_Members},
    {Py_tp_getset,               pymathF64Vec3_GetSet},
    {Py_tp_methods,              pymathF64Vec3_Methods},
    {Py_sq_length,               pymathF64Vec3_Length},
    {Py_sq_item,                 pymathF64Vec3_Item},
    {Py_sq_ass_item,             pymathF64Vec3_AssignItem},
    {Py_bf_getbuffer,            pymathF64Vec3_GetBuffer},
    {Py_bf_releasebuffer,        pymathF64Vec3_ReleaseBuffer},
    {Py_nb_add,                  pymathF64Vec3_Add},
    {Py_nb_subtract,             pymathF64Vec3_Sub},
    {Py_nb_multiply,             pymathF64Vec3_Mul},
    {Py_nb_true_divide,          pymathF64Vec3_Div},
    {Py_nb_floor_divide,         pymathF64Vec3_FloorDiv},
    {Py_nb_remainder,            pymathF64Vec3_Mod},
    {Py_nb_inplace_add,          pymathF64Vec3_IAdd},
    {Py_nb_inplace_subtract,     pymathF64Vec3_ISub},
    {Py_nb_inplace_multiply,     pymathF64Vec3_IMul},
    {Py_nb_inplace_true_divide,  pymathF64Vec3_IDiv},
    {Py_nb_inplace_floor_divide, pymathF64Vec3_IFloorDiv},
    {Py_nb_inplace_remainder,    pymathF64Vec3_IMod},
    {Py_nb_negative,             pymathF64Vec3_Neg},
    {Py_nb_positive,             pymathF64Vec3_Pos},
    {Py_nb_absolute,             pymathF64Vec3_Abs},
    {Py_tp_doc,                  "f64vec3(x=0, y=0, z=0) or f64vec3(v)"},
    {0, NULL},
};

static PyType_Spec pymathF64Vec3_Spec = {
    .name      = "jora.math.f64vec3",
    .basicsize = sizeof(pymathF64Vec3),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF64Vec3_Slots,
};

int pymathF64Vec3_Define(PyObject* module) {
    if (!pymathF64Vec3_Type)
        pymathF64Vec3_Type = (PyTypeObject*)PyType_FromSpec(&pymathF64Vec3_Spec);
    if (!pymathF64Vec3_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f64vec3", (PyObject*)pymathF64Vec3_Type);
}
