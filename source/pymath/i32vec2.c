#include <i32vec2.h>
#include <f32vec2.h>
#include <args.h>

PyTypeObject* pymathI32Vec2_Type = NULL;

static int pymathI32Vec2_InRange(int64_t value) {
    if (value < INT32_MIN || value > INT32_MAX) {
        PyErr_Format(PyExc_OverflowError, "%lld is out of the int32 range", (long long)value);
        return -1;
    }
    return 0;
}

PyObject* pymathI32Vec2_Make(int64_t x, int64_t y) {
    if (pymathI32Vec2_InRange(x) < 0 || pymathI32Vec2_InRange(y) < 0)
        return NULL;
    pymathI32Vec2* self = (pymathI32Vec2*)PyType_GenericAlloc(pymathI32Vec2_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (int32_t)x;
    self->v[1] = (int32_t)y;
    return (PyObject*)self;
}

static void pymathI32Vec2_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// Ints, or anything with __index__; a float is a TypeError.
static PyObject* pymathI32Vec2_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", NULL};
    long long x = 0, y = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|LL:i32vec2", keywords, &x, &y))
        return NULL;
    return pymathI32Vec2_Make(x, y);
}

static PyObject* pymathI32Vec2_Repr(PyObject* self) {
    const int32_t* v = ((pymathI32Vec2*)self)->v;
    return PyUnicode_FromFormat("i32vec2(%d, %d)", (int)v[0], (int)v[1]);
}

static Py_ssize_t pymathI32Vec2_Length(PyObject* self) {
    return 2;
}

static PyObject* pymathI32Vec2_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 2) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyLong_FromLong(((pymathI32Vec2*)self)->v[index]);
}

static int pymathI32Vec2_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 2) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    long long number = PyLong_AsLongLong(value);
    if ((number == -1 && PyErr_Occurred()) || pymathI32Vec2_InRange(number) < 0)
        return -1;
    ((pymathI32Vec2*)self)->v[index] = (int32_t)number;
    return 0;
}

static const Py_ssize_t pymathI32Vec2_Shape[1] = {2};
static const Py_ssize_t pymathI32Vec2_Stride   = sizeof(int32_t);

static int pymathI32Vec2_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathI32Vec2*)self)->v;
    view->len        = sizeof(((pymathI32Vec2*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(int32_t);
    view->format     = (flags & PyBUF_FORMAT) ? "i" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathI32Vec2_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathI32Vec2_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathI32Vec2_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

// Equal by value, to its own type and to the float twin (as 1 == 1.0).
static PyObject* pymathI32Vec2_Compare(PyObject* self, PyObject* other, int op) {
    if (Py_IS_TYPE(other, pymathF32Vec2_Type))
        return pymathF32Vec2_Compare(other, self, op);
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathI32Vec2_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const int32_t* a = ((pymathI32Vec2*)self)->v;
    const int32_t* b = ((pymathI32Vec2*)other)->v;
    bool same = a[0] == b[0] && a[1] == b[1];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// A float, the float twin or true division on either side: the result is the float twin's.
static bool pymathI32Vec2_Contagious(PyObject* left, PyObject* right) {
    return PyFloat_Check(left) || PyFloat_Check(right) || Py_IS_TYPE(left, pymathF32Vec2_Type) || Py_IS_TYPE(right, pymathF32Vec2_Type);
}

// An operand as 2 int64: 2 a vector, 1 an int32 (to every component), 0 anything else, -1 an error.
static int pymathI32Vec2_Operand(PyObject* value, int64_t* out) {
    if (Py_IS_TYPE(value, pymathI32Vec2_Type)) {
        const int32_t* v = ((pymathI32Vec2*)value)->v;
        out[0] = v[0];
        out[1] = v[1];
        return 2;
    }
    if (PyLong_Check(value)) {
        long long number = PyLong_AsLongLong(value);
        if ((number == -1 && PyErr_Occurred()) || pymathI32Vec2_InRange(number) < 0)
            return -1;
        out[0] = out[1] = number;
        return 1;
    }
    return 0;
}

static int pymathI32Vec2_Pair(PyObject* left, PyObject* right, int64_t* a, int64_t* b) {
    int l = pymathI32Vec2_Operand(left, a);
    int r = l > 0 ? pymathI32Vec2_Operand(right, b) : 0;
    if (l < 0 || r < 0)
        return -1;
    return l && r && (l == 2 || r == 2);
}

static int pymathI32Vec2_NonZero(const int64_t* b) {
    if (b[0] == 0 || b[1] == 0) {
        PyErr_SetString(PyExc_ZeroDivisionError, "integer division or modulo by zero");
        return -1;
    }
    return 0;
}

// Python's floor division and modulo.
static int64_t pymathI32Vec2_FloorDivide(int64_t a, int64_t b) {
    int64_t q = a / b;
    return (a % b != 0) && ((a < 0) != (b < 0)) ? q - 1 : q;
}

static int64_t pymathI32Vec2_Modulo(int64_t a, int64_t b) {
    int64_t r = a % b;
    return r != 0 && ((r < 0) != (b < 0)) ? r + b : r;
}

static PyObject* pymathI32Vec2_Add(PyObject* left, PyObject* right) {
    if (pymathI32Vec2_Contagious(left, right))
        return pymathF32Vec2_Add(left, right);
    int64_t a[2], b[2];
    int     done = pymathI32Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec2_Make(a[0] + b[0], a[1] + b[1]);
}

static PyObject* pymathI32Vec2_Sub(PyObject* left, PyObject* right) {
    if (pymathI32Vec2_Contagious(left, right))
        return pymathF32Vec2_Sub(left, right);
    int64_t a[2], b[2];
    int     done = pymathI32Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec2_Make(a[0] - b[0], a[1] - b[1]);
}

static PyObject* pymathI32Vec2_Mul(PyObject* left, PyObject* right) {
    if (pymathI32Vec2_Contagious(left, right))
        return pymathF32Vec2_Mul(left, right);
    int64_t a[2], b[2];
    int     done = pymathI32Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    return pymathI32Vec2_Make(a[0] * b[0], a[1] * b[1]);
}

static PyObject* pymathI32Vec2_FloorDiv(PyObject* left, PyObject* right) {
    if (pymathI32Vec2_Contagious(left, right))
        return pymathF32Vec2_FloorDiv(left, right);
    int64_t a[2], b[2];
    int     done = pymathI32Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec2_NonZero(b) < 0)
        return NULL;
    return pymathI32Vec2_Make(pymathI32Vec2_FloorDivide(a[0], b[0]), pymathI32Vec2_FloorDivide(a[1], b[1]));
}

static PyObject* pymathI32Vec2_Mod(PyObject* left, PyObject* right) {
    if (pymathI32Vec2_Contagious(left, right))
        return pymathF32Vec2_Mod(left, right);
    int64_t a[2], b[2];
    int     done = pymathI32Vec2_Pair(left, right, a, b);
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec2_NonZero(b) < 0)
        return NULL;
    return pymathI32Vec2_Make(pymathI32Vec2_Modulo(a[0], b[0]), pymathI32Vec2_Modulo(a[1], b[1]));
}

// True division always gives the float twin.
static PyObject* pymathI32Vec2_Div(PyObject* left, PyObject* right) {
    return pymathF32Vec2_Div(left, right);
}

// In place. An int vector cannot hold a float result: then NotImplemented, and Python falls back to
// the binary operator, binding the name to a new float vector (as int += float does).
static PyObject* pymathI32Vec2_IAdd(PyObject* left, PyObject* right) {
    int64_t a[2], b[2];
    int     done = Py_IS_TYPE(left, pymathI32Vec2_Type) && !pymathI32Vec2_Contagious(left, right) ? pymathI32Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[2] = {a[0] + b[0], a[1] + b[1]};
    if (pymathI32Vec2_InRange(r[0]) < 0 || pymathI32Vec2_InRange(r[1]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec2*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec2_ISub(PyObject* left, PyObject* right) {
    int64_t a[2], b[2];
    int     done = Py_IS_TYPE(left, pymathI32Vec2_Type) && !pymathI32Vec2_Contagious(left, right) ? pymathI32Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[2] = {a[0] - b[0], a[1] - b[1]};
    if (pymathI32Vec2_InRange(r[0]) < 0 || pymathI32Vec2_InRange(r[1]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec2*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec2_IMul(PyObject* left, PyObject* right) {
    int64_t a[2], b[2];
    int     done = Py_IS_TYPE(left, pymathI32Vec2_Type) && !pymathI32Vec2_Contagious(left, right) ? pymathI32Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    int64_t r[2] = {a[0] * b[0], a[1] * b[1]};
    if (pymathI32Vec2_InRange(r[0]) < 0 || pymathI32Vec2_InRange(r[1]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec2*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec2_IFloorDiv(PyObject* left, PyObject* right) {
    int64_t a[2], b[2];
    int     done = Py_IS_TYPE(left, pymathI32Vec2_Type) && !pymathI32Vec2_Contagious(left, right) ? pymathI32Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec2_NonZero(b) < 0)
        return NULL;
    int64_t r[2] = {pymathI32Vec2_FloorDivide(a[0], b[0]), pymathI32Vec2_FloorDivide(a[1], b[1])};
    if (pymathI32Vec2_InRange(r[0]) < 0 || pymathI32Vec2_InRange(r[1]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec2*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec2_IMod(PyObject* left, PyObject* right) {
    int64_t a[2], b[2];
    int     done = Py_IS_TYPE(left, pymathI32Vec2_Type) && !pymathI32Vec2_Contagious(left, right) ? pymathI32Vec2_Pair(left, right, a, b) : 0;
    if (done <= 0)
        return done < 0 ? NULL : Py_NewRef(Py_NotImplemented);
    if (pymathI32Vec2_NonZero(b) < 0)
        return NULL;
    int64_t r[2] = {pymathI32Vec2_Modulo(a[0], b[0]), pymathI32Vec2_Modulo(a[1], b[1])};
    if (pymathI32Vec2_InRange(r[0]) < 0 || pymathI32Vec2_InRange(r[1]) < 0)
        return NULL;
    int32_t* v = ((pymathI32Vec2*)left)->v;
    v[0] = (int32_t)r[0];
    v[1] = (int32_t)r[1];
    return Py_NewRef(left);
}

static PyObject* pymathI32Vec2_Neg(PyObject* self) {
    const int32_t* v = ((pymathI32Vec2*)self)->v;
    return pymathI32Vec2_Make(-(int64_t)v[0], -(int64_t)v[1]);
}

// +v: a copy.
static PyObject* pymathI32Vec2_Pos(PyObject* self) {
    const int32_t* v = ((pymathI32Vec2*)self)->v;
    return pymathI32Vec2_Make(v[0], v[1]);
}

static PyObject* pymathI32Vec2_Abs(PyObject* self) {
    const int32_t* v = ((pymathI32Vec2*)self)->v;
    return pymathI32Vec2_Make(v[0] < 0 ? -(int64_t)v[0] : v[0], v[1] < 0 ? -(int64_t)v[1] : v[1]);
}

static PyObject* pymathI32Vec2_Copy(PyObject* self, PyObject* unused) {
    return pymathI32Vec2_Pos(self);
}

static PyObject* pymathI32Vec2_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathI32Vec2_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathI32Vec2_Type) < 0)
        return NULL;
    const int32_t* a = ((pymathI32Vec2*)args[0])->v;
    const int32_t* b = ((pymathI32Vec2*)args[1])->v;
    return PyLong_FromLongLong((int64_t)a[0] * b[0] + (int64_t)a[1] * b[1]);
}

static PyMemberDef pymathI32Vec2_Members[] = {
    {"x", Py_T_INT, offsetof(pymathI32Vec2, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathI32Vec2, v[1]), 0, NULL},
    {NULL},
};

// (type, (x, y, ...)): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathI32Vec2_Reduce(PyObject* self, PyObject* unused) {
    const int32_t* v = ((pymathI32Vec2*)self)->v;
    return Py_BuildValue("O(ii)", (PyObject*)Py_TYPE(self), (int)v[0], (int)v[1]);
}

static PyMethodDef pymathI32Vec2_Methods[] = {
    {"__reduce__", pymathI32Vec2_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy", pymathI32Vec2_Copy, METH_NOARGS, "copy()"},
    {"dot", (PyCFunction)(void (*)(void))pymathI32Vec2_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b) -> int"},
    {NULL},
};

static PyType_Slot pymathI32Vec2_Slots[] = {
    {Py_tp_new,                  pymathI32Vec2_New},
    {Py_tp_repr,                 pymathI32Vec2_Repr},
    {Py_tp_dealloc,              pymathI32Vec2_Free},
    {Py_tp_richcompare,          pymathI32Vec2_Compare},
    {Py_tp_members,              pymathI32Vec2_Members},
    {Py_tp_methods,              pymathI32Vec2_Methods},
    {Py_sq_length,               pymathI32Vec2_Length},
    {Py_sq_item,                 pymathI32Vec2_Item},
    {Py_sq_ass_item,             pymathI32Vec2_AssignItem},
    {Py_bf_getbuffer,            pymathI32Vec2_GetBuffer},
    {Py_bf_releasebuffer,        pymathI32Vec2_ReleaseBuffer},
    {Py_nb_add,                  pymathI32Vec2_Add},
    {Py_nb_subtract,             pymathI32Vec2_Sub},
    {Py_nb_multiply,             pymathI32Vec2_Mul},
    {Py_nb_true_divide,          pymathI32Vec2_Div},
    {Py_nb_floor_divide,         pymathI32Vec2_FloorDiv},
    {Py_nb_remainder,            pymathI32Vec2_Mod},
    {Py_nb_inplace_add,          pymathI32Vec2_IAdd},
    {Py_nb_inplace_subtract,     pymathI32Vec2_ISub},
    {Py_nb_inplace_multiply,     pymathI32Vec2_IMul},
    {Py_nb_inplace_floor_divide, pymathI32Vec2_IFloorDiv},
    {Py_nb_inplace_remainder,    pymathI32Vec2_IMod},
    {Py_nb_negative,             pymathI32Vec2_Neg},
    {Py_nb_positive,             pymathI32Vec2_Pos},
    {Py_nb_absolute,             pymathI32Vec2_Abs},
    {Py_tp_doc,                  "i32vec2(x=0, y=0)"},
    {0, NULL},
};

static PyType_Spec pymathI32Vec2_Spec = {
    .name      = "jora.math.i32vec2",
    .basicsize = sizeof(pymathI32Vec2),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathI32Vec2_Slots,
};

int pymathI32Vec2_Define(PyObject* module) {
    if (!pymathI32Vec2_Type)
        pymathI32Vec2_Type = (PyTypeObject*)PyType_FromSpec(&pymathI32Vec2_Spec);
    if (!pymathI32Vec2_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32vec2", (PyObject*)pymathI32Vec2_Type);
}
