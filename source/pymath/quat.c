#include <mat4.h>
#include <quat.h>
#include <vec3.h>

PyTypeObject* pymathQuat_Type = NULL;

#define pymathQuat_Twin NULL

PYMATH_FLOATS(pymathQuat, 4)

static PyObject* pymathQuat_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", "w", NULL};
    double v[4] = {0.0, 0.0, 0.0, 1.0};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32quat", keywords, &v[0], &v[1], &v[2], &v[3]))
        return NULL;
    return pymath_Make(type, 4, v);
}

static PyObject* pymathQuat_Repr(PyObject* self) {
    return pymath_Repr(self, 4, 3);
}

static void pymathQuat_Load(PyObject* self, double* q) {
    for (int i = 0; i < 4; ++i)
        q[i] = pymath_Values(self)[i];
}

// a * b, Hamilton: the rotation b, then a.
static void pymathQuat_Product(const double* a, const double* b, double* out) {
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

// v + 2w(u x v) + 2u x (u x v), u the vector part: v turned by a unit quaternion.
static void pymathQuat_Turn(const double* q, const double* v, double* out) {
    double t[3] = {
        2 * (q[1] * v[2] - q[2] * v[1]),
        2 * (q[2] * v[0] - q[0] * v[2]),
        2 * (q[0] * v[1] - q[1] * v[0]),
    };
    out[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
    out[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
    out[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

static int pymathQuat_Normalize(double* q, int n) {
    double length = 0.0;
    for (int i = 0; i < n; ++i)
        length += q[i] * q[i];
    length = sqrt(length);
    if (length == 0.0 || !isfinite(length)) {
        PyErr_SetString(PyExc_ValueError, "zero-length vector");
        return -1;
    }
    for (int i = 0; i < n; ++i)
        q[i] /= length;
    return 0;
}

// The rotation whose images of the axes are the rows x, y, z (orthonormal).
static void pymathQuat_FromRows(const double* x, const double* y, const double* z, double* q) {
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

static void pymathQuat_Cross(const double* a, const double* b, double* out) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static int pymathQuat_Vec3(const char* function, int position, PyObject* value, double* out) {
    if (jora_Instance(function, position, value, pymathVec3_Type) < 0)
        return -1;
    for (int i = 0; i < 3; ++i)
        out[i] = pymath_Values(value)[i];
    return 0;
}

// operators ------------------------------------------------------------------------------------

static PyObject* pymathQuat_Mul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathQuat_Type) || !Py_IS_TYPE(right, pymathQuat_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double a[4], b[4], out[4];
    pymathQuat_Load(left, a);
    pymathQuat_Load(right, b);
    pymathQuat_Product(a, b, out);
    return pymath_Make(pymathQuat_Type, 4, out);
}

static PyObject* pymathQuat_IMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathQuat_Type) || !Py_IS_TYPE(right, pymathQuat_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double a[4], b[4], out[4];
    pymathQuat_Load(left, a);
    pymathQuat_Load(right, b);
    pymathQuat_Product(a, b, out);
    for (int i = 0; i < 4; ++i)
        pymath_Values(left)[i] = (float)out[i];
    return Py_NewRef(left);
}

// q @ v: the vec3 turned (q taken as unit).
static PyObject* pymathQuat_MatMul(PyObject* left, PyObject* right) {
    if (!Py_IS_TYPE(left, pymathQuat_Type) || !Py_IS_TYPE(right, pymathVec3_Type))
        Py_RETURN_NOTIMPLEMENTED;
    double q[4], v[3], out[3];
    pymathQuat_Load(left, q);
    for (int i = 0; i < 3; ++i)
        v[i] = pymath_Values(right)[i];
    pymathQuat_Turn(q, v, out);
    return pymath_Make(pymathVec3_Type, 3, out);
}

// ~q: the inverse, conjugate / |q|^2.
static PyObject* pymathQuat_Invert(PyObject* self) {
    double q[4];
    pymathQuat_Load(self, q);
    double length = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (length == 0.0) {
        PyErr_SetString(PyExc_ValueError, "zero quaternion has no inverse");
        return NULL;
    }
    double out[4] = {-q[0] / length, -q[1] / length, -q[2] / length, q[3] / length};
    return pymath_Make(pymathQuat_Type, 4, out);
}

static PyObject* pymathQuat_Neg(PyObject* self) {
    return pymath_Unary(self, '-', 4);
}

// methods --------------------------------------------------------------------------------------

static PyObject* pymathQuat_Conjugate(PyObject* self, PyObject* unused) {
    double q[4];
    pymathQuat_Load(self, q);
    double out[4] = {-q[0], -q[1], -q[2], q[3]};
    return pymath_Make(pymathQuat_Type, 4, out);
}

static PyObject* pymathQuat_Normalized(PyObject* self, PyObject* unused) {
    double q[4];
    pymathQuat_Load(self, q);
    if (pymathQuat_Normalize(q, 4) < 0)
        return NULL;
    return pymath_Make(pymathQuat_Type, 4, q);
}

static PyObject* pymathQuat_GetLength(PyObject* self, void* closure) {
    double q[4];
    pymathQuat_Load(self, q);
    return PyFloat_FromDouble(sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]));
}

static PyObject* pymathQuat_Dot(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], pymathQuat_Type) < 0 ||
        jora_Instance("dot", 2, args[1], pymathQuat_Type) < 0)
        return NULL;
    double sum = 0.0;
    for (int i = 0; i < 4; ++i)
        sum += (double)pymath_Values(args[0])[i] * pymath_Values(args[1])[i];
    return PyFloat_FromDouble(sum);
}

// lerp for rotations is spherical: the shortest arc from a at t = 0 to b at t = 1, constant angular
// speed; unit inputs.
static PyObject* pymathQuat_Lerp(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    double t = 0.0;
    if (jora_Positional("lerp", nargs, 3, 3) < 0 || jora_Instance("lerp", 1, args[0], pymathQuat_Type) < 0 ||
        jora_Instance("lerp", 2, args[1], pymathQuat_Type) < 0 || jora_Double(args[2], &t) < 0)
        return NULL;
    double a[4], b[4], out[4];
    pymathQuat_Load(args[0], a);
    pymathQuat_Load(args[1], b);
    double cosine = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (cosine < 0.0) {
        cosine = -cosine;
        for (int i = 0; i < 4; ++i)
            b[i] = -b[i];
    }
    double ka = 1.0 - t, kb = t;
    if (cosine < 0.9995) {
        double angle = acos(cosine);
        double sine  = sin(angle);
        ka           = sin((1.0 - t) * angle) / sine;
        kb           = sin(t * angle) / sine;
    }
    for (int i = 0; i < 4; ++i)
        out[i] = ka * a[i] + kb * b[i];
    if (cosine >= 0.9995 && pymathQuat_Normalize(out, 4) < 0)
        return NULL;
    return pymath_Make(pymathQuat_Type, 4, out);
}

static PyObject* pymathQuat_AxisAngle(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double axis[3], angle = 0.0;
    if (jora_Positional("axis_angle", nargs, 2, 2) < 0 || pymathQuat_Vec3("axis_angle", 1, args[0], axis) < 0 ||
        jora_Double(args[1], &angle) < 0 || pymathQuat_Normalize(axis, 3) < 0)
        return NULL;
    double s = sin(angle / 2);
    double q[4] = {axis[0] * s, axis[1] * s, axis[2] * s, cos(angle / 2)};
    return pymath_Make((PyTypeObject*)cls, 4, q);
}

// The shortest rotation taking the direction a to the direction b.
static PyObject* pymathQuat_FromTo(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double a[3], b[3], q[4];
    if (jora_Positional("from_to", nargs, 2, 2) < 0 || pymathQuat_Vec3("from_to", 1, args[0], a) < 0 ||
        pymathQuat_Vec3("from_to", 2, args[1], b) < 0 || pymathQuat_Normalize(a, 3) < 0 || pymathQuat_Normalize(b, 3) < 0)
        return NULL;
    double d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    if (d < -0.999999) {                                    // opposite: half a turn about any normal of a
        double other[3] = {fabs(a[0]) < 0.9 ? 1.0 : 0.0, fabs(a[0]) < 0.9 ? 0.0 : 1.0, 0.0};
        pymathQuat_Cross(a, other, q);
        q[3] = 0.0;
        pymathQuat_Normalize(q, 3);
    } else {
        pymathQuat_Cross(a, b, q);
        q[3] = 1.0 + d;
        if (pymathQuat_Normalize(q, 4) < 0)
            return NULL;
    }
    return pymath_Make((PyTypeObject*)cls, 4, q);
}

// The orientation of a node whose +z looks along `forward`, +y as near `up` as it can be.
static PyObject* pymathQuat_LookAt(PyObject* cls, PyObject* const* args, Py_ssize_t nargs) {
    double z[3], up[3] = {0.0, 1.0, 0.0}, x[3], y[3], q[4];
    if (jora_Positional("look_at", nargs, 1, 2) < 0 || pymathQuat_Vec3("look_at", 1, args[0], z) < 0 ||
        (nargs > 1 && pymathQuat_Vec3("look_at", 2, args[1], up) < 0) || pymathQuat_Normalize(z, 3) < 0)
        return NULL;
    pymathQuat_Cross(up, z, x);
    if (pymathQuat_Normalize(x, 3) < 0) {
        PyErr_SetString(PyExc_ValueError, "forward is parallel to up");
        return NULL;
    }
    pymathQuat_Cross(z, x, y);
    pymathQuat_FromRows(x, y, z, q);
    return pymath_Make((PyTypeObject*)cls, 4, q);
}

// The rotation of a basis: its axis rows, scale taken out (rows mutually orthogonal).
static PyObject* pymathQuat_FromMat4(PyObject* cls, PyObject* matrix) {
    if (jora_Instance("from_mat4", 1, matrix, pymathMat4_Type) < 0)
        return NULL;
    const float* m = pymath_Values(matrix);
    double       rows[3][3], q[4];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            rows[i][j] = m[i * 4 + j];
        if (pymathQuat_Normalize(rows[i], 3) < 0)
            return NULL;
    }
    pymathQuat_FromRows(rows[0], rows[1], rows[2], q);
    if (pymathQuat_Normalize(q, 4) < 0)
        return NULL;
    return pymath_Make((PyTypeObject*)cls, 4, q);
}

// The images of the axes under the rotation (the quaternion taken as unit).
static PyObject* pymathQuat_GetDir(PyObject* self, void* closure) {
    double q[4], axis[3] = {0.0, 0.0, 0.0}, out[3];
    pymathQuat_Load(self, q);
    axis[(intptr_t)closure] = 1.0;
    pymathQuat_Turn(q, axis, out);
    return pymath_Make(pymathVec3_Type, 3, out);
}

static PyMemberDef pymathQuat_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathQuat, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathQuat, v[1]), 0, NULL},
    {"z", Py_T_FLOAT, offsetof(pymathQuat, v[2]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathQuat, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathQuat_GetSet[] = {
    {"dir_x",  pymathQuat_GetDir,    NULL, "the image of +x", (void*)0},
    {"dir_y",  pymathQuat_GetDir,    NULL, "the image of +y", (void*)1},
    {"dir_z",  pymathQuat_GetDir,    NULL, "the image of +z", (void*)2},
    {"length", pymathQuat_GetLength, NULL, "the norm",        NULL},
    {NULL},
};

#define PYMATH_FAST (PyCFunction)(void (*)(void))

static PyMethodDef pymathQuat_Methods[] = {
    {"copy",       pymathQuat_Copy,                 METH_NOARGS,                "copy()"},
    {"conjugate",  pymathQuat_Conjugate,            METH_NOARGS,                "conjugate(): (-x, -y, -z, w), the inverse of a unit quaternion"},
    {"normalized", pymathQuat_Normalized,           METH_NOARGS,                "normalized(): of length 1; ValueError for zero"},
    {"dot",        PYMATH_FAST pymathQuat_Dot,      METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"lerp",       PYMATH_FAST pymathQuat_Lerp,     METH_FASTCALL | METH_STATIC, "lerp(a, b, t): spherical, along the shortest arc; unit inputs"},
    {"axis_angle", PYMATH_FAST pymathQuat_AxisAngle, METH_FASTCALL | METH_CLASS, "axis_angle(axis, radians)"},
    {"from_to",    PYMATH_FAST pymathQuat_FromTo,   METH_FASTCALL | METH_CLASS,  "from_to(a, b): the shortest rotation taking a to b"},
    {"look_at",    PYMATH_FAST pymathQuat_LookAt,   METH_FASTCALL | METH_CLASS,  "look_at(forward, up=(0, 1, 0)): +z along forward, +y towards up"},
    {"from_mat4",  pymathQuat_FromMat4,             METH_O | METH_CLASS,         "from_mat4(m): the rotation of a basis, scale taken out"},
    {NULL},
};

static PyType_Slot pymathQuat_Slots[] = {
    {Py_tp_new,                 pymathQuat_New},
    {Py_tp_repr,                pymathQuat_Repr},
    {Py_tp_members,             pymathQuat_Members},
    {Py_tp_getset,              pymathQuat_GetSet},
    {Py_tp_methods,             pymathQuat_Methods},
    {Py_nb_multiply,            pymathQuat_Mul},
    {Py_nb_inplace_multiply,    pymathQuat_IMul},
    {Py_nb_matrix_multiply,     pymathQuat_MatMul},
    {Py_nb_invert,              pymathQuat_Invert},
    {Py_nb_negative,            pymathQuat_Neg},
    {Py_tp_doc,                 "f32quat(x=0, y=0, z=0, w=1): a rotation, w the real part; a * b turns by b, then a"},
    PYMATH_FLOATS_SLOTS(pymathQuat),
    {0, NULL},
};

static PyType_Spec pymathQuat_Spec = {
    .name      = "jora.math.f32quat",
    .basicsize = sizeof(pymathQuat),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathQuat_Slots,
};

int pymathQuat_Define(PyObject* module) {
    if (!pymathQuat_Type)
        pymathQuat_Type = (PyTypeObject*)PyType_FromSpec(&pymathQuat_Spec);
    if (!pymathQuat_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32quat", (PyObject*)pymathQuat_Type);
}
