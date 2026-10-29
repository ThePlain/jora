#include <f64vec2.h>
#include <f32vec2.h>
#include <args.h>

PyTypeObject* pymathF64Vec2_Type = NULL;

PyObject* pymathF64Vec2_Make(double x, double y) {
    pymathF64Vec2* self = (pymathF64Vec2*)PyType_GenericAlloc(pymathF64Vec2_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = x;
    self->v[1] = y;
    return (PyObject*)self;
}

static void pymathF64Vec2_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// f64vec2(x=0, y=0), or f64vec2(v): v another precision's vector of 2 (f32vec2).
static PyObject* pymathF64Vec2_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", NULL};
    if (PyTuple_Size(args) == 1 && (!kwgs || PyDict_Size(kwgs) == 0)) {
        PyObject* from = PyTuple_GetItem(args, 0);
        if (Py_IS_TYPE(from, pymathF32Vec2_Type)) {
            const float* o = ((pymathF32Vec2*)from)->v;
            return pymathF64Vec2_Make(o[0], o[1]);
        }
    }
    double x = 0.0, y = 0.0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dd:f64vec2", keywords, &x, &y))
        return NULL;
    return pymathF64Vec2_Make(x, y);
}

// Each component as Python writes a float: the shortest text that reads back the same double.
static PyObject* pymathF64Vec2_Repr(PyObject* self) {
    const double* v = ((pymathF64Vec2*)self)->v;
    char* text[2] = {NULL};
    PyObject* result = NULL;
    for (int i = 0; i < 2; ++i)
        if (!(text[i] = PyOS_double_to_string(v[i], 'r', 0, 0, NULL)))
            goto done;
    result = PyUnicode_FromFormat("f64vec2(%s, %s)", text[0], text[1]);
done:
    for (int i = 0; i < 2; ++i)
        PyMem_Free(text[i]);
    return result;
}

static Py_ssize_t pymathF64Vec2_Length(PyObject* self) {
    return 2;
}

static PyObject* pymathF64Vec2_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 2) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF64Vec2*)self)->v[index]);
}

static int pymathF64Vec2_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 2) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    ((pymathF64Vec2*)self)->v[index] = number;
    return 0;
}

static const Py_ssize_t pymathF64Vec2_Shape[1] = {2};
static const Py_ssize_t pymathF64Vec2_Stride   = sizeof(double);

static int pymathF64Vec2_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF64Vec2*)self)->v;
    view->len        = sizeof(((pymathF64Vec2*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(double);
    view->format     = (flags & PyBUF_FORMAT) ? "d" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF64Vec2_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF64Vec2_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF64Vec2_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

// Equal by value, to its own type.
static PyObject* pymathF64Vec2_Compare(PyObject* self, PyObject* other, int op) {
    if (op != Py_EQ && op != Py_NE)
        Py_RETURN_NOTIMPLEMENTED;
    const double* a = ((pymathF64Vec2*)self)->v;
    bool same;
    if (Py_IS_TYPE(other, pymathF64Vec2_Type)) {
        const double* b = ((pymathF64Vec2*)other)->v;
        same = a[0] == b[0] && a[1] == b[1];
    } else {
        Py_RETURN_NOTIMPLEMENTED;
    }
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// An operand as 2 doubles: 2 a vector, 1 a number (to every component),
// 0 anything else, -1 an error.
static int pymathF64Vec2_Operand(PyObject* value, double* out) {
    if (Py_IS_TYPE(value, pymathF64Vec2_Type)) {
        const double* v = ((pymathF64Vec2*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        return 2;
    }
    if (PyFloat_Check(value) || PyLong_Check(value)) {
        double number = PyFloat_AsDouble(value);
        if (number == -1.0 && PyErr_Occurred())
            return -1;
        out[0] = out[1] = number;
        return 1;
    }
    return 0;
}

// Both operands, a vector on at least one side: 1, 0 when they are not ours (NotImplemented), -1 an error.
static int pymathF64Vec2_Pair(PyObject* left, PyObject* right, double* a, double* b) {
    int l = pymathF64Vec2_Operand(left, a);
    int r = l > 0 ? pymathF64Vec2_Operand(right, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    return l && r && (l == 2 || r == 2);
}

static int pymathF64Vec2_NonZero(const double* b) {
    if (b[0] == 0.0 || b[1] == 0.0) {
        PyErr_SetString(PyExc_ZeroDivisionError, "float division by zero");
        return -1;
    }
    return 0;
}

// Python's float modulo: the sign of the divisor.
static double pymathF64Vec2_Modulo(double a, double b) {
    double m = fmod(a, b);
    return m != 0.0 && ((m < 0.0) != (b < 0.0)) ? m + b : m;
}

static PyObject* pymathF64Vec2_Add(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec2_Make(a[0] + b[0], a[1] + b[1]);
}

static PyObject* pymathF64Vec2_Sub(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec2_Make(a[0] - b[0], a[1] - b[1]);
}

static PyObject* pymathF64Vec2_Mul(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathF64Vec2_Make(a[0] * b[0], a[1] * b[1]);
}

static PyObject* pymathF64Vec2_Div(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec2_Make(a[0] / b[0], a[1] / b[1]);
}

static PyObject* pymathF64Vec2_FloorDiv(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec2_Make(floor(a[0] / b[0]), floor(a[1] / b[1]));
}

static PyObject* pymathF64Vec2_Mod(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = pymathF64Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    return pymathF64Vec2_Make(pymathF64Vec2_Modulo(a[0], b[0]), pymathF64Vec2_Modulo(a[1], b[1]));
}

// In place: every reference sees the change; nothing is written unless the whole result is.
static PyObject* pymathF64Vec2_IAdd(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (a[0] + b[0]);
    v[1] = (a[1] + b[1]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_ISub(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (a[0] - b[0]);
    v[1] = (a[1] - b[1]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_IMul(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (a[0] * b[0]);
    v[1] = (a[1] * b[1]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_IDiv(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (a[0] / b[0]);
    v[1] = (a[1] / b[1]);
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_IFloorDiv(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (floor(a[0] / b[0]));
    v[1] = (floor(a[1] / b[1]));
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_IMod(PyObject* left, PyObject* right) {
    double a[2], b[2];
    int    done = Py_IS_TYPE(left, pymathF64Vec2_Type) ? pymathF64Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathF64Vec2_NonZero(b) < 0)
        return NULL;
    double* v = ((pymathF64Vec2*)left)->v;
    v[0] = (pymathF64Vec2_Modulo(a[0], b[0]));
    v[1] = (pymathF64Vec2_Modulo(a[1], b[1]));
    return Py_NewRef(left);
}

static PyObject* pymathF64Vec2_Neg(PyObject* self) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return pymathF64Vec2_Make(-v[0], -v[1]);
}

// +v: a copy.
static PyObject* pymathF64Vec2_Pos(PyObject* self) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return pymathF64Vec2_Make(v[0], v[1]);
}

static PyObject* pymathF64Vec2_Abs(PyObject* self) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return pymathF64Vec2_Make(fabs(v[0]), fabs(v[1]));
}

static PyObject* pymathF64Vec2_Copy(PyObject* self, PyObject* unused) {
    return pymathF64Vec2_Pos(self);
}

static double pymathF64Vec2_Norm(const double* v) {
    return sqrt((double)v[0] * v[0] + (double)v[1] * v[1]);
}

static PyObject* pymathF64Vec2_GetLength(PyObject* self, void* closure) {
    return PyFloat_FromDouble(pymathF64Vec2_Norm(((pymathF64Vec2*)self)->v));
}

// self / |self|; ValueError for a zero vector.
static PyObject* pymathF64Vec2_Normalized(PyObject* self, PyObject* unused) {
    const double* v = ((pymathF64Vec2*)self)->v;
    double length = pymathF64Vec2_Norm(v);
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return NULL;
    }
    return pymathF64Vec2_Make(v[0] / length, v[1] / length);
}

static PyObject* pymathF64Vec2_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathF64Vec2_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec2*)args[0])->v;
    const double* b = ((pymathF64Vec2*)args[1])->v;
    return PyFloat_FromDouble((double)a[0] * b[0] + (double)a[1] * b[1]);
}

// a + (b - a) * t
static PyObject* pymathF64Vec2_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("lerp", 2, args[1], pymathF64Vec2_Type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    const double* a = ((pymathF64Vec2*)args[0])->v;
    const double* b = ((pymathF64Vec2*)args[1])->v;
    return pymathF64Vec2_Make(a[0] + ((double)b[0] - a[0]) * t, a[1] + ((double)b[1] - a[1]) * t);
}

static PyObject* pymathF64Vec2_Min(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("min", nargs, 2, 2) < 0 || jora_Instance("min", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("min", 2, args[1], pymathF64Vec2_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec2*)args[0])->v;
    const double* b = ((pymathF64Vec2*)args[1])->v;
    return pymathF64Vec2_Make(a[0] < b[0] ? a[0] : b[0], a[1] < b[1] ? a[1] : b[1]);
}

static PyObject* pymathF64Vec2_Max(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("max", nargs, 2, 2) < 0 || jora_Instance("max", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("max", 2, args[1], pymathF64Vec2_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec2*)args[0])->v;
    const double* b = ((pymathF64Vec2*)args[1])->v;
    return pymathF64Vec2_Make(a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1]);
}

// Each component between lo and hi.
static PyObject* pymathF64Vec2_Clamp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("clamp", nargs, 3, 3) < 0 || jora_Instance("clamp", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("clamp", 2, args[1], pymathF64Vec2_Type) < 0 || jora_Instance("clamp", 3, args[2], pymathF64Vec2_Type) < 0)
        return NULL;
    const double* v  = ((pymathF64Vec2*)args[0])->v;
    const double* lo = ((pymathF64Vec2*)args[1])->v;
    const double* hi = ((pymathF64Vec2*)args[2])->v;
    return pymathF64Vec2_Make(v[0] < lo[0] ? lo[0] : v[0] > hi[0] ? hi[0] : v[0], v[1] < lo[1] ? lo[1] : v[1] > hi[1] ? hi[1] : v[1]);
}

// (type, (x, y, ...)): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF64Vec2_Reduce(PyObject* self, PyObject* unused) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return Py_BuildValue("O(dd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1]);
}

// Measured from +y towards +x, like a bearing.
static PyObject* pymathF64Vec2_GetAngle(PyObject* self, void* closure) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return PyFloat_FromDouble(atan2(v[0], v[1]));
}

// a x b in the plane: the z of the 3D cross product, + when b lies counter-clockwise of a.
static PyObject* pymathF64Vec2_Cross(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("cross", nargs, 2, 2) < 0 || jora_Instance("cross", 1, args[0], pymathF64Vec2_Type) < 0 ||
        jora_Instance("cross", 2, args[1], pymathF64Vec2_Type) < 0)
        return NULL;
    const double* a = ((pymathF64Vec2*)args[0])->v;
    const double* b = ((pymathF64Vec2*)args[1])->v;
    return PyFloat_FromDouble((double)a[0] * b[1] - (double)a[1] * b[0]);
}

// The vector turned a quarter counter-clockwise (left) or clockwise (right), y up.
static PyObject* pymathF64Vec2_GetLeft(PyObject* self, void* closure) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return pymathF64Vec2_Make(-v[1], v[0]);
}

static PyObject* pymathF64Vec2_GetRight(PyObject* self, void* closure) {
    const double* v = ((pymathF64Vec2*)self)->v;
    return pymathF64Vec2_Make(v[1], -v[0]);
}

static PyMemberDef pymathF64Vec2_Members[] = {
    {"x", Py_T_DOUBLE, offsetof(pymathF64Vec2, v[0]), 0, NULL},
    {"y", Py_T_DOUBLE, offsetof(pymathF64Vec2, v[1]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathF64Vec2_GetSet[] = {
    {"angle", pymathF64Vec2_GetAngle, NULL, "atan2(x, y): from +y towards +x", NULL},
    {"left", pymathF64Vec2_GetLeft, NULL, "(-y, x): a quarter turn counter-clockwise", NULL},
    {"right", pymathF64Vec2_GetRight, NULL, "(y, -x): a quarter turn clockwise", NULL},
    {"length", pymathF64Vec2_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathF64Vec2_Methods[] = {
    {"copy",       pymathF64Vec2_Copy,       METH_NOARGS, "copy()"},
    {"normalized", pymathF64Vec2_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",   (PyCFunction)(void (*)(void))pymathF64Vec2_Dot,   METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"lerp",  (PyCFunction)(void (*)(void))pymathF64Vec2_Lerp,  METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"min",   (PyCFunction)(void (*)(void))pymathF64Vec2_Min,   METH_FASTCALL | METH_STATIC, "min(a, b): component-wise"},
    {"max",   (PyCFunction)(void (*)(void))pymathF64Vec2_Max,   METH_FASTCALL | METH_STATIC, "max(a, b): component-wise"},
    {"clamp", (PyCFunction)(void (*)(void))pymathF64Vec2_Clamp, METH_FASTCALL | METH_STATIC, "clamp(v, lo, hi): component-wise"},
    {"__reduce__", pymathF64Vec2_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"cross", (PyCFunction)(void (*)(void))pymathF64Vec2_Cross, METH_FASTCALL | METH_STATIC, "cross(a, b): a.x * b.y - a.y * b.x"},
    {NULL},
};

static PyType_Slot pymathF64Vec2_Slots[] = {
    {Py_tp_new,                  pymathF64Vec2_New},
    {Py_tp_repr,                 pymathF64Vec2_Repr},
    {Py_tp_dealloc,              pymathF64Vec2_Free},
    {Py_tp_richcompare,          pymathF64Vec2_Compare},
    {Py_tp_members,              pymathF64Vec2_Members},
    {Py_tp_getset,               pymathF64Vec2_GetSet},
    {Py_tp_methods,              pymathF64Vec2_Methods},
    {Py_sq_length,               pymathF64Vec2_Length},
    {Py_sq_item,                 pymathF64Vec2_Item},
    {Py_sq_ass_item,             pymathF64Vec2_AssignItem},
    {Py_bf_getbuffer,            pymathF64Vec2_GetBuffer},
    {Py_bf_releasebuffer,        pymathF64Vec2_ReleaseBuffer},
    {Py_nb_add,                  pymathF64Vec2_Add},
    {Py_nb_subtract,             pymathF64Vec2_Sub},
    {Py_nb_multiply,             pymathF64Vec2_Mul},
    {Py_nb_true_divide,          pymathF64Vec2_Div},
    {Py_nb_floor_divide,         pymathF64Vec2_FloorDiv},
    {Py_nb_remainder,            pymathF64Vec2_Mod},
    {Py_nb_inplace_add,          pymathF64Vec2_IAdd},
    {Py_nb_inplace_subtract,     pymathF64Vec2_ISub},
    {Py_nb_inplace_multiply,     pymathF64Vec2_IMul},
    {Py_nb_inplace_true_divide,  pymathF64Vec2_IDiv},
    {Py_nb_inplace_floor_divide, pymathF64Vec2_IFloorDiv},
    {Py_nb_inplace_remainder,    pymathF64Vec2_IMod},
    {Py_nb_negative,             pymathF64Vec2_Neg},
    {Py_nb_positive,             pymathF64Vec2_Pos},
    {Py_nb_absolute,             pymathF64Vec2_Abs},
    {Py_tp_doc,                  "f64vec2(x=0, y=0) or f64vec2(v)"},
    {0, NULL},
};

static PyType_Spec pymathF64Vec2_Spec = {
    .name      = "jora.math.f64vec2",
    .basicsize = sizeof(pymathF64Vec2),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF64Vec2_Slots,
};

int pymathF64Vec2_Define(PyObject* module) {
    if (!pymathF64Vec2_Type)
        pymathF64Vec2_Type = (PyTypeObject*)PyType_FromSpec(&pymathF64Vec2_Spec);
    if (!pymathF64Vec2_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f64vec2", (PyObject*)pymathF64Vec2_Type);
}
