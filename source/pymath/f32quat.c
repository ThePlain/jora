#include <f32mat4.h>
#include <f32quat.h>
#include <f32vec3.h>
#include <args.h>

PyTypeObject* pymathF32Quat_Type = NULL;

PyObject* pymathF32Quat_Make(double x, double y, double z, double w) {
    pymathF32Quat* self = (pymathF32Quat*)PyType_GenericAlloc(pymathF32Quat_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (float)x;
    self->v[1] = (float)y;
    self->v[2] = (float)z;
    self->v[3] = (float)w;
    return (PyObject*)self;
}

static void pymathF32Quat_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

static PyObject* pymathF32Quat_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", "w", NULL};
    double x = 0.0, y = 0.0, z = 0.0, w = 1.0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32quat", keywords, &x, &y, &z, &w))
        return NULL;
    return pymathF32Quat_Make(x, y, z, w);
}

static PyObject* pymathF32Quat_Repr(PyObject* self) {
    const float* v = ((pymathF32Quat*)self)->v;
    char text[128];
    snprintf(text, sizeof(text), "%.3f, %.3f, %.3f, %.3f", (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
    return PyUnicode_FromFormat("f32quat(%s)", text);
}

static Py_ssize_t pymathF32Quat_Length(PyObject* self) {
    return 4;
}

static PyObject* pymathF32Quat_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF32Quat*)self)->v[index]);
}

static int pymathF32Quat_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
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
    ((pymathF32Quat*)self)->v[index] = (float)number;
    return 0;
}

static const Py_ssize_t pymathF32Quat_Shape[1] = {4};
static const Py_ssize_t pymathF32Quat_Stride   = sizeof(float);

static int pymathF32Quat_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF32Quat*)self)->v;
    view->len        = sizeof(((pymathF32Quat*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(float);
    view->format     = (flags & PyBUF_FORMAT) ? "f" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF32Quat_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF32Quat_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF32Quat_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyObject* pymathF32Quat_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathF32Quat_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* a = ((pymathF32Quat*)self)->v;
    const float* b = ((pymathF32Quat*)other)->v;
    bool same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

static PyObject* pymathF32Quat_Copy(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Quat*)self)->v;
    return pymathF32Quat_Make(v[0], v[1], v[2], v[3]);
}

static void pymathF32Quat_Load(PyObject* self, double* q) {
    const float* v = ((pymathF32Quat*)self)->v;
    q[0] = v[0];
    q[1] = v[1];
    q[2] = v[2];
    q[3] = v[3];
}

// a * b, Hamilton: the rotation b, then a.
static void pymathF32Quat_Product(const double* a, const double* b, double* out) {
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

// v + 2w(u x v) + 2u x (u x v), u the vector part: v turned by a unit quaternion.
static void pymathF32Quat_Turn(const double* q, const double* v, double* out) {
    double t[3] = {
        2 * (q[1] * v[2] - q[2] * v[1]),
        2 * (q[2] * v[0] - q[0] * v[2]),
        2 * (q[0] * v[1] - q[1] * v[0]),
    };
    out[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
    out[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
    out[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

static int pymathF32Quat_Unit(double length) {
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return -1;
    }
    return 0;
}

static int pymathF32Quat_Normalize3(double* v) {
    double length = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (pymathF32Quat_Unit(length) < 0)
        return -1;
    v[0] /= length;
    v[1] /= length;
    v[2] /= length;
    return 0;
}

static int pymathF32Quat_Normalize4(double* q) {
    double length = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (pymathF32Quat_Unit(length) < 0)
        return -1;
    q[0] /= length;
    q[1] /= length;
    q[2] /= length;
    q[3] /= length;
    return 0;
}

// The rotation whose images of the axes are the rows x, y, z (orthonormal).
static void pymathF32Quat_FromRows(const double* x, const double* y, const double* z, double* q) {
    double trace = x[0] + y[1] + z[2];
    if (trace > 0.0) {
        double s = 2.0 * sqrt(trace + 1.0);
        q[3] = s / 4;
        q[0] = (y[2] - z[1]) / s;
        q[1] = (z[0] - x[2]) / s;
        q[2] = (x[1] - y[0]) / s;
    } else if (x[0] > y[1] && x[0] > z[2]) {
        double s = 2.0 * sqrt(1.0 + x[0] - y[1] - z[2]);
        q[0] = s / 4;
        q[1] = (x[1] + y[0]) / s;
        q[2] = (z[0] + x[2]) / s;
        q[3] = (y[2] - z[1]) / s;
    } else if (y[1] > z[2]) {
        double s = 2.0 * sqrt(1.0 + y[1] - x[0] - z[2]);
        q[1] = s / 4;
        q[0] = (x[1] + y[0]) / s;
        q[2] = (y[2] + z[1]) / s;
        q[3] = (z[0] - x[2]) / s;
    } else {
        double s = 2.0 * sqrt(1.0 + z[2] - x[0] - y[1]);
        q[2] = s / 4;
        q[0] = (z[0] + x[2]) / s;
        q[1] = (y[2] + z[1]) / s;
        q[3] = (x[1] - y[0]) / s;
    }
}

static void pymathF32Quat_Cross(const double* a, const double* b, double* out) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static int pymathF32Quat_Vec3(const char* function, int position, PyObject* value, double* out) {
    if (jora_Instance(function, position, value, pymathF32Vec3_Type) < 0)
        return -1;
    const float* v = ((pymathF32Vec3*)value)->v;
    out[0] = v[0];
    out[1] = v[1];
    out[2] = v[2];
    return 0;
}

// operators ------------------------------------------------------------------------------------

static PyObject* pymathF32Quat_Mul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathF32Quat_Type) || !Py_IS_TYPE(right, pymathF32Quat_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double a[4], b[4], out[4];
    pymathF32Quat_Load(left, a);
    pymathF32Quat_Load(right, b);
    pymathF32Quat_Product(a, b, out);
    return pymathF32Quat_Make(out[0], out[1], out[2], out[3]);
}

static PyObject* pymathF32Quat_IMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathF32Quat_Type) || !Py_IS_TYPE(right, pymathF32Quat_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double a[4], b[4], out[4];
    pymathF32Quat_Load(left, a);
    pymathF32Quat_Load(right, b);
    pymathF32Quat_Product(a, b, out);
    float* v = ((pymathF32Quat*)left)->v;
    v[0] = (float)out[0];
    v[1] = (float)out[1];
    v[2] = (float)out[2];
    v[3] = (float)out[3];
    return Py_NewRef(left);
}

// q @ v: the vec3 turned (q taken as unit).
static PyObject* pymathF32Quat_MatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathF32Quat_Type) || !Py_IS_TYPE(right, pymathF32Vec3_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* r = ((pymathF32Vec3*)right)->v;
    double       q[4], v[3] = {r[0], r[1], r[2]}, out[3];
    pymathF32Quat_Load(left, q);
    pymathF32Quat_Turn(q, v, out);
    return pymathF32Vec3_Make(out[0], out[1], out[2]);
}

// ~q: the inverse, conjugate / |q|^2.
static PyObject* pymathF32Quat_Invert(PyObject* self) {
    double q[4];
    pymathF32Quat_Load(self, q);
    double length = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (length == 0.0) {
        PyErr_SetString(PyExc_ValueError, "zero quaternion has no inverse");
        return NULL;
    }
    return pymathF32Quat_Make(-q[0] / length, -q[1] / length, -q[2] / length, q[3] / length);
}

static PyObject* pymathF32Quat_Neg(PyObject* self) {
    const float* v = ((pymathF32Quat*)self)->v;
    return pymathF32Quat_Make(-v[0], -v[1], -v[2], -v[3]);
}

// methods --------------------------------------------------------------------------------------

static PyObject* pymathF32Quat_Conjugate(PyObject* self, PyObject* unused) {
    double q[4];
    pymathF32Quat_Load(self, q);
    return pymathF32Quat_Make(-q[0], -q[1], -q[2], q[3]);
}

static PyObject* pymathF32Quat_Normalized(PyObject* self, PyObject* unused) {
    double q[4];
    pymathF32Quat_Load(self, q);
    if (pymathF32Quat_Normalize4(q) < 0)
        return NULL;
    return pymathF32Quat_Make(q[0], q[1], q[2], q[3]);
}

static PyObject* pymathF32Quat_GetLength(PyObject* self, void* closure) {
    double q[4];
    pymathF32Quat_Load(self, q);
    return PyFloat_FromDouble(sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]));
}

static PyObject* pymathF32Quat_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathF32Quat_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathF32Quat_Type) < 0)
        return NULL;
    const float* a = ((pymathF32Quat*)args[0])->v;
    const float* b = ((pymathF32Quat*)args[1])->v;
    return PyFloat_FromDouble((double)a[0] * b[0] + (double)a[1] * b[1] + (double)a[2] * b[2] + (double)a[3] * b[3]);
}

// lerp for rotations is spherical: the shortest arc from a at t = 0 to b at t = 1, constant angular
// speed; unit inputs.
static PyObject* pymathF32Quat_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], pymathF32Quat_Type) < 0 ||
        jora_Instance("lerp", 2, args[1], pymathF32Quat_Type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    double a[4], b[4], out[4];
    pymathF32Quat_Load(args[0], a);
    pymathF32Quat_Load(args[1], b);
    double cosine = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (cosine < 0.0) {
        cosine = -cosine;
        b[0]   = -b[0];
        b[1]   = -b[1];
        b[2]   = -b[2];
        b[3]   = -b[3];
    }
    double ka = 1.0 - t, kb = t;
    if (cosine < 0.9995) {
        double angle = acos(cosine);
        double sine  = sin(angle);
        ka           = sin((1.0 - t) * angle) / sine;
        kb           = sin(t * angle) / sine;
    }
    out[0] = ka * a[0] + kb * b[0];
    out[1] = ka * a[1] + kb * b[1];
    out[2] = ka * a[2] + kb * b[2];
    out[3] = ka * a[3] + kb * b[3];
    if (cosine >= 0.9995 && pymathF32Quat_Normalize4(out) < 0)
        return NULL;
    return pymathF32Quat_Make(out[0], out[1], out[2], out[3]);
}

static PyObject* pymathF32Quat_AxisAngle(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double axis[3], angle = 0.0;
    if (jora_Positional("axis_angle", nargs, 2, 2) < 0 || pymathF32Quat_Vec3("axis_angle", 1, args[0], axis) < 0 ||
        jora_Double(args[1], &angle) < 0 || pymathF32Quat_Normalize3(axis) < 0)
        return NULL;
    double s = sin(angle / 2);
    return pymathF32Quat_Make(axis[0] * s, axis[1] * s, axis[2] * s, cos(angle / 2));
}

// The shortest rotation taking the direction a to the direction b.
static PyObject* pymathF32Quat_FromTo(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double a[3], b[3], q[4];
    if (jora_Positional("from_to", nargs, 2, 2) < 0 || pymathF32Quat_Vec3("from_to", 1, args[0], a) < 0 ||
        pymathF32Quat_Vec3("from_to", 2, args[1], b) < 0 || pymathF32Quat_Normalize3(a) < 0 || pymathF32Quat_Normalize3(b) < 0)
        return NULL;
    double d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    if (d < -0.999999) {                                    // opposite: half a turn about any normal of a
        double other[3] = {fabs(a[0]) < 0.9 ? 1.0 : 0.0, fabs(a[0]) < 0.9 ? 0.0 : 1.0, 0.0};
        pymathF32Quat_Cross(a, other, q);
        q[3] = 0.0;
        pymathF32Quat_Normalize3(q);
    } else {
        pymathF32Quat_Cross(a, b, q);
        q[3] = 1.0 + d;
        if (pymathF32Quat_Normalize4(q) < 0)
            return NULL;
    }
    return pymathF32Quat_Make(q[0], q[1], q[2], q[3]);
}

// The orientation of a node whose +z looks along `forward`, +y as near `up` as it can be.
static PyObject* pymathF32Quat_LookAt(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double z[3], up[3] = {0.0, 1.0, 0.0}, x[3], y[3], q[4];
    if (jora_Positional("look_at", nargs, 1, 2) < 0 || pymathF32Quat_Vec3("look_at", 1, args[0], z) < 0 ||
        (nargs > 1 && pymathF32Quat_Vec3("look_at", 2, args[1], up) < 0) || pymathF32Quat_Normalize3(z) < 0)
        return NULL;
    pymathF32Quat_Cross(up, z, x);
    if (pymathF32Quat_Normalize3(x) < 0) {
        PyErr_SetString(PyExc_ValueError, "forward is parallel to up");
        return NULL;
    }
    pymathF32Quat_Cross(z, x, y);
    pymathF32Quat_FromRows(x, y, z, q);
    return pymathF32Quat_Make(q[0], q[1], q[2], q[3]);
}

// The rotation of a basis: its axis rows, scale taken out (rows mutually orthogonal).
static PyObject* pymathF32Quat_FromMat4(PyObject* cls, PyObject* matrix) {
    if (jora_Instance("from_mat4", 1, matrix, pymathF32Mat4_Type) < 0)
        return NULL;
    const float* m = ((pymathF32Mat4*)matrix)->v;
    double       rows[3][3], q[4];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            rows[i][j] = m[i * 4 + j];
        if (pymathF32Quat_Normalize3(rows[i]) < 0)
            return NULL;
    }
    pymathF32Quat_FromRows(rows[0], rows[1], rows[2], q);
    if (pymathF32Quat_Normalize4(q) < 0)
        return NULL;
    return pymathF32Quat_Make(q[0], q[1], q[2], q[3]);
}

// The images of the axes under the rotation (the quaternion taken as unit).
static PyObject* pymathF32Quat_GetDir(PyObject* self, void* closure) {
    double q[4], axis[3] = {0.0, 0.0, 0.0}, out[3];
    pymathF32Quat_Load(self, q);
    axis[(intptr_t)closure] = 1.0;
    pymathF32Quat_Turn(q, axis, out);
    return pymathF32Vec3_Make(out[0], out[1], out[2]);
}

static PyMemberDef pymathF32Quat_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathF32Quat, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathF32Quat, v[1]), 0, NULL},
    {"z", Py_T_FLOAT, offsetof(pymathF32Quat, v[2]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathF32Quat, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathF32Quat_GetSet[] = {
    {"dir_x",  pymathF32Quat_GetDir,    NULL, "the image of +x", (void*)0},
    {"dir_y",  pymathF32Quat_GetDir,    NULL, "the image of +y", (void*)1},
    {"dir_z",  pymathF32Quat_GetDir,    NULL, "the image of +z", (void*)2},
    {"length", pymathF32Quat_GetLength, NULL, "the norm",        NULL},
    {NULL},
};

#define PYMATH_FAST (PyCFunction)(void (*)(void))

// (type, components): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF32Quat_Reduce(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Quat*)self)->v;
    return Py_BuildValue("O(dddd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
}

static PyMethodDef pymathF32Quat_Methods[] = {
    {"__reduce__", pymathF32Quat_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy",       pymathF32Quat_Copy,                 METH_NOARGS,                "copy()"},
    {"conjugate",  pymathF32Quat_Conjugate,            METH_NOARGS,                "conjugate(): (-x, -y, -z, w), the inverse of a unit quaternion"},
    {"normalized", pymathF32Quat_Normalized,           METH_NOARGS,                "normalized(): of length 1; ValueError for zero"},
    {"dot",        PYMATH_FAST pymathF32Quat_Dot,      METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"lerp",       PYMATH_FAST pymathF32Quat_Lerp,     METH_FASTCALL | METH_STATIC, "lerp(a, b, t): spherical, along the shortest arc; unit inputs"},
    {"axis_angle", PYMATH_FAST pymathF32Quat_AxisAngle, METH_FASTCALL | METH_CLASS, "axis_angle(axis, radians)"},
    {"from_to",    PYMATH_FAST pymathF32Quat_FromTo,   METH_FASTCALL | METH_CLASS,  "from_to(a, b): the shortest rotation taking a to b"},
    {"look_at",    PYMATH_FAST pymathF32Quat_LookAt,   METH_FASTCALL | METH_CLASS,  "look_at(forward, up=(0, 1, 0)): +z along forward, +y towards up"},
    {"from_mat4",  pymathF32Quat_FromMat4,             METH_O | METH_CLASS,         "from_mat4(m): the rotation of a basis, scale taken out"},
    {NULL},
};

static PyType_Slot pymathF32Quat_Slots[] = {
    {Py_tp_new,                 pymathF32Quat_New},
    {Py_tp_repr,                pymathF32Quat_Repr},
    {Py_tp_members,             pymathF32Quat_Members},
    {Py_tp_getset,              pymathF32Quat_GetSet},
    {Py_tp_methods,             pymathF32Quat_Methods},
    {Py_nb_multiply,            pymathF32Quat_Mul},
    {Py_nb_inplace_multiply,    pymathF32Quat_IMul},
    {Py_nb_matrix_multiply,     pymathF32Quat_MatMul},
    {Py_nb_invert,              pymathF32Quat_Invert},
    {Py_nb_negative,            pymathF32Quat_Neg},
    {Py_tp_dealloc,             pymathF32Quat_Free},
    {Py_tp_richcompare,         pymathF32Quat_Compare},
    {Py_sq_length,              pymathF32Quat_Length},
    {Py_sq_item,                pymathF32Quat_Item},
    {Py_sq_ass_item,            pymathF32Quat_AssignItem},
    {Py_bf_getbuffer,           pymathF32Quat_GetBuffer},
    {Py_bf_releasebuffer,       pymathF32Quat_ReleaseBuffer},
    {Py_tp_doc,                 "f32quat(x=0, y=0, z=0, w=1): a rotation, w the real part; a * b turns by b, then a"},
    {0, NULL},
};

static PyType_Spec pymathF32Quat_Spec = {
    .name      = "jora.math.f32quat",
    .basicsize = sizeof(pymathF32Quat),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF32Quat_Slots,
};

int pymathF32Quat_Define(PyObject* module) {
    if (!pymathF32Quat_Type)
        pymathF32Quat_Type = (PyTypeObject*)PyType_FromSpec(&pymathF32Quat_Spec);
    if (!pymathF32Quat_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32quat", (PyObject*)pymathF32Quat_Type);
}
