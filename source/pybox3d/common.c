#include <gen.h>

const joraMathAPI* pyb3_Math = NULL;

// cleanup and errors -----------------------------------------------------------------------------

void* pyb3_Keep(pyb3Cleanup* cleanup, size_t bytes) {
    if (cleanup->count == (int)(sizeof(cleanup->blocks) / sizeof(cleanup->blocks[0]))) {
        PyErr_SetString(PyExc_RuntimeError, "too many temporary arrays in one call");
        return NULL;
    }
    void* block = PyMem_Calloc(bytes ? bytes : 1, 1);
    if (!block)
        return PyErr_NoMemory();
    cleanup->blocks[cleanup->count++] = block;
    return block;
}

void pyb3_Release(pyb3Cleanup* cleanup) {
    for (int i = 0; i < cleanup->count; ++i)
        PyMem_Free(cleanup->blocks[i]);
    cleanup->count = 0;
}

// The first exception a callback raised and no call raised yet (GIL held around it).
static PyObject* pyb3_Pending = NULL;

int pyb3_Check(void) {
    if (!pyb3_Pending)
        return 0;
    PyObject* pending = pyb3_Pending;
    pyb3_Pending      = NULL;
    PyErr_SetRaisedException(pending);
    return -1;
}

void pyb3_Defer(PyObject* callable) {
    if (!pyb3_Pending)
        pyb3_Pending = PyErr_GetRaisedException();
    else
        PyErr_WriteUnraisable(callable);
}

// entities -------------------------------------------------------------------------------------

pyb3Entity* pyb3_Adopt(pyb3World* world, PyTypeObject* type, int kind) {
    pyb3Entity* entity = (pyb3Entity*)PyType_GenericAlloc(type, 0);
    if (!entity)
        return NULL;
    entity->world = world;
    entity->kind  = kind;
    entity->next  = world->entities;
    if (world->entities)
        world->entities->prev = entity;
    world->entities = entity;
    return entity;                                          // this reference is the world's
}

void pyb3_Forget(pyb3Entity* entity) {
    pyb3World* world = entity->world;
    if (!world)
        return;
    if (entity->prev)
        entity->prev->next = entity->next;
    else
        world->entities = entity->next;
    if (entity->next)
        entity->next->prev = entity->prev;
    entity->prev = entity->next = NULL;
    entity->world               = NULL;
    Py_DECREF((PyObject*)entity);
}

// A body is going: its shapes and joints go with it.
void pyb3_ForgetBody(b3BodyId id) {
    int count = b3Body_GetShapeCount(id);
    if (count > 0) {
        b3ShapeId* shapes = PyMem_Calloc((size_t)count, sizeof(b3ShapeId));
        if (shapes) {
            count = b3Body_GetShapes(id, shapes, count);
            for (int i = 0; i < count; ++i) {
                pyb3Entity* shape = (pyb3Entity*)b3Shape_GetUserData(shapes[i]);
                if (shape)
                    pyb3_Forget(shape);
            }
            PyMem_Free(shapes);
        }
    }
    count = b3Body_GetJointCount(id);
    if (count > 0) {
        b3JointId* joints = PyMem_Calloc((size_t)count, sizeof(b3JointId));
        if (joints) {
            count = b3Body_GetJoints(id, joints, count);
            for (int i = 0; i < count; ++i) {
                pyb3Entity* joint = (pyb3Entity*)b3Joint_GetUserData(joints[i]);
                if (joint)
                    pyb3_Forget(joint);
            }
            PyMem_Free(joints);
        }
    }
    pyb3Entity* body = (pyb3Entity*)b3Body_GetUserData(id);
    if (body)
        pyb3_Forget(body);
}

int pyb3_WorldId(PyObject* self, b3WorldId* id) {
    pyb3World* world = (pyb3World*)self;
    if (!world->alive || !b3World_IsValid(world->id)) {
        PyErr_SetString(PyExc_RuntimeError, "the world is destroyed");
        return -1;
    }
    *id = world->id;
    return 0;
}

#define PYB3_ID_GETTER(Name, Field, Valid, Text)                         \
    int Name(PyObject* self, b3##Field##Id* id) {                        \
        pyb3Entity* entity = (pyb3Entity*)self;                          \
        if (!entity->world || !Valid(entity->id.Text)) {                 \
            PyErr_SetString(PyExc_RuntimeError, "the " #Text " is destroyed"); \
            return -1;                                                   \
        }                                                                \
        *id = entity->id.Text;                                           \
        return 0;                                                        \
    }

PYB3_ID_GETTER(pyb3_BodyId,  Body,  b3Body_IsValid,  body)
PYB3_ID_GETTER(pyb3_ShapeId, Shape, b3Shape_IsValid, shape)
PYB3_ID_GETTER(pyb3_JointId, Joint, b3Joint_IsValid, joint)

// numbers and vectors ---------------------------------------------------------------------------

int pyb3_Fields(PyObject* value, Py_ssize_t count, const char* what) {
    if (PyUnicode_Check(value) || PyBytes_Check(value) || !PySequence_Check(value)) {
        PyErr_Format(PyExc_TypeError, "%s: expected a sequence of %zd", what, count);
        return -1;
    }
    Py_ssize_t length = PySequence_Size(value);
    if (length < 0)
        return -1;
    if (length != count) {
        PyErr_Format(PyExc_TypeError, "%s: expected %zd items, got %zd", what, count, length);
        return -1;
    }
    return 0;
}

int pyb3_ToFloat(PyObject* value, float* out) {
    return jora_Float(value, out);
}

int pyb3_ToDouble(PyObject* value, double* out) {
    return jora_Double(value, out);
}

int pyb3_ToBool(PyObject* value, bool* out) {
    int flag = PyObject_IsTrue(value);
    if (flag < 0)
        return -1;
    *out = flag != 0;
    return 0;
}

int pyb3_ToInt(PyObject* value, int* out) {
    return jora_Int(value, out);
}

int pyb3_ToInt32(PyObject* value, int32_t* out) {
    int number = 0;
    if (jora_Int(value, &number) < 0)
        return -1;
    *out = number;
    return 0;
}

int pyb3_ToU32(PyObject* value, uint32_t* out) {
    unsigned int number = 0;
    if (jora_UInt(value, &number) < 0)
        return -1;
    *out = number;
    return 0;
}

int pyb3_ToU64(PyObject* value, uint64_t* out) {
    PyObject* index = PyNumber_Index(value);
    if (!index)
        return -1;
    unsigned long long number = PyLong_AsUnsignedLongLong(index);
    Py_DECREF(index);
    if (number == (unsigned long long)-1 && PyErr_Occurred())
        return -1;
    *out = number;
    return 0;
}

int pyb3_ToBodyType(PyObject* value, b3BodyType* out) {
    int type = 0;
    if (jora_Int(value, &type) < 0)
        return -1;
    if (type < b3_staticBody || type > b3_dynamicBody) {
        PyErr_Format(PyExc_ValueError, "%d is no body type", type);
        return -1;
    }
    *out = (b3BodyType)type;
    return 0;
}

// `count` floats from a jora.math value of that size or any sequence of numbers.
static int pyb3_Floats(PyObject* value, int count, float* out, const char* what) {
    if (count == 3 && (Py_IS_TYPE(value, pyb3_Math->f32vec3) || Py_IS_TYPE(value, pyb3_Math->i32vec3))) {
        bool floats = Py_IS_TYPE(value, pyb3_Math->f32vec3);
        for (int i = 0; i < 3; ++i)
            out[i] = floats ? pyb3_Math->floats(value)[i] : (float)pyb3_Math->ints(value)[i];
        return 0;
    }
    if (count == 4 && (Py_IS_TYPE(value, pyb3_Math->f32quat) || Py_IS_TYPE(value, pyb3_Math->f32vec4))) {
        memcpy(out, pyb3_Math->floats(value), 4 * sizeof(float));
        return 0;
    }
    if (pyb3_Fields(value, count, what) < 0)
        return -1;
    for (int i = 0; i < count; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = jora_Float(item, &out[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    return 0;
}

int pyb3_ToVec3(PyObject* value, b3Vec3* out) {
    float v[3];
    if (pyb3_Floats(value, 3, v, "a vector") < 0)
        return -1;
    *out = (b3Vec3){v[0], v[1], v[2]};
    return 0;
}

int pyb3_ToQuat(PyObject* value, b3Quat* out) {
    float v[4];
    if (pyb3_Floats(value, 4, v, "a quaternion") < 0)
        return -1;
    *out = (b3Quat){{v[0], v[1], v[2]}, v[3]};
    return 0;
}

// Two items of a sequence through two converters.
static int pyb3_Pair(PyObject* value, const char* what, int (*first)(PyObject*, void*), void* a,
                     int (*second)(PyObject*, void*), void* b) {
    if (pyb3_Fields(value, 2, what) < 0)
        return -1;
    PyObject* x = PySequence_GetItem(value, 0);
    PyObject* y = x ? PySequence_GetItem(value, 1) : NULL;
    int       result = (!x || !y || first(x, a) < 0 || second(y, b) < 0) ? -1 : 0;
    Py_XDECREF(x);
    Py_XDECREF(y);
    return result;
}

int pyb3_ToTransform(PyObject* value, b3Transform* out) {
    return pyb3_Pair(value, "a transform (position, rotation)", (int (*)(PyObject*, void*))pyb3_ToVec3, &out->p,
                     (int (*)(PyObject*, void*))pyb3_ToQuat, &out->q);
}

int pyb3_ToAABB(PyObject* value, b3AABB* out) {
    return pyb3_Pair(value, "a box (lower, upper)", (int (*)(PyObject*, void*))pyb3_ToVec3, &out->lowerBound,
                     (int (*)(PyObject*, void*))pyb3_ToVec3, &out->upperBound);
}

int pyb3_ToPlane(PyObject* value, b3Plane* out) {
    return pyb3_Pair(value, "a plane (normal, offset)", (int (*)(PyObject*, void*))pyb3_ToVec3, &out->normal,
                     (int (*)(PyObject*, void*))pyb3_ToFloat, &out->offset);
}

int pyb3_ToMatrix3(PyObject* value, b3Matrix3* out) {
    if (pyb3_Fields(value, 3, "a matrix (three columns)") < 0)
        return -1;
    b3Vec3* columns[3] = {&out->cx, &out->cy, &out->cz};
    for (int i = 0; i < 3; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = pyb3_ToVec3(item, columns[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    return 0;
}

int pyb3_ToString(PyObject* value, const char** out) {
    if (value == Py_None) {
        *out = NULL;
        return 0;
    }
    *out = PyUnicode_AsUTF8AndSize(value, NULL);           // lives as long as `value`, the call's argument
    return *out ? 0 : -1;
}

PyObject* pyb3_FromVec3(b3Vec3 value) {
    double v[3] = {value.x, value.y, value.z};
    return pyb3_Math->make_floats(pyb3_Math->f32vec3, 3, v);
}

PyObject* pyb3_FromQuat(b3Quat value) {
    double v[4] = {value.v.x, value.v.y, value.v.z, value.s};
    return pyb3_Math->make_floats(pyb3_Math->f32quat, 4, v);
}

PyObject* pyb3_FromTransform(b3Transform value) {
    return Py_BuildValue("(NN)", pyb3_FromVec3(value.p), pyb3_FromQuat(value.q));
}

PyObject* pyb3_FromAABB(b3AABB value) {
    return Py_BuildValue("(NN)", pyb3_FromVec3(value.lowerBound), pyb3_FromVec3(value.upperBound));
}

PyObject* pyb3_FromMatrix3(b3Matrix3 value) {
    return Py_BuildValue("(NNN)", pyb3_FromVec3(value.cx), pyb3_FromVec3(value.cy), pyb3_FromVec3(value.cz));
}

PyObject* pyb3_FromPlane(b3Plane value) {
    return Py_BuildValue("(Nd)", pyb3_FromVec3(value.normal), (double)value.offset);
}

PyObject* pyb3_FromString(const char* value) {
    if (!value)
        Py_RETURN_NONE;
    return PyUnicode_FromString(value);
}

// points and proxies ---------------------------------------------------------------------------

// Points from a buffer of float32 triples (array('f'), an (n, 3) float32 array, one f32vec3) or a
// sequence of vectors.
int pyb3_ToPoints(PyObject* value, b3Vec3** out, int* count, pyb3Cleanup* cleanup) {
    if (PyObject_CheckBuffer(value) && !PyBytes_Check(value)) {
        Py_buffer view;
        if (PyObject_GetBuffer(value, &view, PyBUF_FORMAT | PyBUF_C_CONTIGUOUS) < 0)
            return -1;
        int ok = view.format && strcmp(view.format, "f") == 0 && view.len % (Py_ssize_t)sizeof(b3Vec3) == 0;
        if (!ok) {
            PyBuffer_Release(&view);
            PyErr_SetString(PyExc_TypeError, "points: a buffer of float32 x, y, z triples");
            return -1;
        }
        int n = (int)(view.len / (Py_ssize_t)sizeof(b3Vec3));
        *out  = pyb3_Keep(cleanup, (size_t)n * sizeof(b3Vec3));
        if (*out)
            memcpy(*out, view.buf, (size_t)view.len);
        PyBuffer_Release(&view);
        *count = n;
        return *out ? 0 : -1;
    }
    PyObject* items = PySequence_Tuple(value);
    if (!items)
        return -1;
    int n = (int)PyTuple_Size(items);
    *out  = pyb3_Keep(cleanup, (size_t)n * sizeof(b3Vec3));
    int failed = *out ? 0 : -1;
    for (int i = 0; !failed && i < n; ++i)
        failed = pyb3_ToVec3(PyTuple_GetItem(items, i), &(*out)[i]);
    Py_DECREF(items);
    *count = n;
    return failed;
}

// (points, radius): the convex hull of the points, inflated by the radius.
int pyb3_ToProxy(PyObject* value, b3ShapeProxy* out, pyb3Cleanup* cleanup) {
    if (pyb3_Fields(value, 2, "a proxy (points, radius)") < 0)
        return -1;
    PyObject* points = PySequence_GetItem(value, 0);
    PyObject* radius = points ? PySequence_GetItem(value, 1) : NULL;
    b3Vec3*   array  = NULL;
    int       count  = 0;
    int       result = -1;
    if (points && radius && pyb3_ToPoints(points, &array, &count, cleanup) == 0 && jora_Float(radius, &out->radius) == 0) {
        if (count < 1 || count > B3_MAX_SHAPE_CAST_POINTS)
            PyErr_Format(PyExc_ValueError, "a proxy has 1 to %d points, got %d", B3_MAX_SHAPE_CAST_POINTS, count);
        else {
            out->points = array;
            out->count  = count;
            result      = 0;
        }
    }
    Py_XDECREF(points);
    Py_XDECREF(radius);
    return result;
}

PyObject* pyb3_FromProxy(const b3ShapeProxy* value) {
    PyObject* points = PyTuple_New(value->points ? value->count : 0);
    for (int i = 0; points && value->points && i < value->count; ++i) {
        PyObject* point = pyb3_FromVec3(value->points[i]);
        if (!point)
            Py_CLEAR(points);
        else
            PyTuple_SetItem(points, i, point);
    }
    return points ? Py_BuildValue("(Nd)", points, (double)value->radius) : NULL;
}

int pyb3_ToMaterials(PyObject* value, b3SurfaceMaterial** out, int* count, pyb3Cleanup* cleanup) {
    PyObject* items = PySequence_Tuple(value);
    if (!items)
        return -1;
    int n  = (int)PyTuple_Size(items);
    *out   = pyb3_Keep(cleanup, (size_t)n * sizeof(b3SurfaceMaterial));
    int failed = *out ? 0 : -1;
    for (int i = 0; !failed && i < n; ++i)
        failed = pyb3_ToSurfaceMaterial(PyTuple_GetItem(items, i), &(*out)[i], cleanup);
    Py_DECREF(items);
    *count = n;
    return failed;
}

int pyb3_ToFilterOrDefault(PyObject* value, b3QueryFilter* out) {
    if (!value || value == Py_None) {
        *out = b3DefaultQueryFilter();
        return 0;
    }
    pyb3Cleanup cleanup = {0};
    int         result  = pyb3_ToQueryFilter(value, out, &cleanup);
    pyb3_Release(&cleanup);
    return result;
}

// ids to objects and back -----------------------------------------------------------------------

PyObject* pyb3_FromWorld(b3WorldId id) {
    PyObject* world = b3World_IsValid(id) ? (PyObject*)b3World_GetUserData(id) : NULL;
    return Py_NewRef(world ? world : Py_None);
}

#define PYB3_FROM(Name, Type, Valid, Get)                                         \
    PyObject* Name(Type id) {                                                     \
        PyObject* object = (B3_IS_NON_NULL(id) && Valid(id)) ? (PyObject*)Get(id) : NULL; \
        return Py_NewRef(object ? object : Py_None);                              \
    }

PYB3_FROM(pyb3_FromBody,  b3BodyId,  b3Body_IsValid,  b3Body_GetUserData)
PYB3_FROM(pyb3_FromShape, b3ShapeId, b3Shape_IsValid, b3Shape_GetUserData)
PYB3_FROM(pyb3_FromJoint, b3JointId, b3Joint_IsValid, b3Joint_GetUserData)

int pyb3_ToBodyId(PyObject* value, b3BodyId* out) {
    if (!Py_IS_TYPE(value, pyb3Body_Type)) {
        PyErr_SetString(PyExc_TypeError, "expected a Body");
        return -1;
    }
    return pyb3_BodyId(value, out);
}

int pyb3_ToShapeId(PyObject* value, b3ShapeId* out) {
    if (!Py_IS_TYPE(value, pyb3Shape_Type)) {
        PyErr_SetString(PyExc_TypeError, "expected a Shape");
        return -1;
    }
    return pyb3_ShapeId(value, out);
}

int pyb3_ToJointId(PyObject* value, b3JointId* out) {
    if (!PyObject_TypeCheck(value, pyb3Joint_Type)) {
        PyErr_SetString(PyExc_TypeError, "expected a Joint");
        return -1;
    }
    return pyb3_JointId(value, out);
}

// geometry objects -------------------------------------------------------------------------------

PyObject* pyb3_GeometryTake(PyTypeObject* type, void* data) {
    if (!data) {
        PyErr_SetString(PyExc_ValueError, "Box3D could not make the geometry");
        return NULL;
    }
    pyb3Geometry* self = (pyb3Geometry*)PyType_GenericAlloc(type, 0);
    if (!self)
        return NULL;                                        // leaks `data`: out of memory anyway
    self->data = data;
    return (PyObject*)self;
}

PyObject* pyb3_HullTake(b3HullData* hull) {
    return pyb3_GeometryTake(pyb3Hull_Type, hull);
}

PyObject* pyb3_HullFromBox(const b3BoxHull* box) {
    return pyb3_GeometryTake(pyb3Hull_Type, b3CloneHull(&box->base));
}

PyObject* pyb3_MeshTake(b3MeshData* mesh) {
    return pyb3_GeometryTake(pyb3MeshData_Type, mesh);
}

PyObject* pyb3_HeightFieldTake(b3HeightFieldData* heightField) {
    return pyb3_GeometryTake(pyb3HeightField_Type, heightField);
}

#define PYB3_TO_GEOMETRY(Name, Type, CType, What)                                  \
    int Name(PyObject* value, const CType** out) {                                 \
        if (!Py_IS_TYPE(value, Type)) {                                            \
            PyErr_SetString(PyExc_TypeError, "expected a " What);                  \
            return -1;                                                             \
        }                                                                          \
        *out = (const CType*)((pyb3Geometry*)value)->data;                         \
        return 0;                                                                  \
    }

PYB3_TO_GEOMETRY(pyb3_ToHull,        pyb3Hull_Type,        b3HullData,        "Hull")
PYB3_TO_GEOMETRY(pyb3_ToMeshData,    pyb3MeshData_Type,    b3MeshData,        "MeshData")
PYB3_TO_GEOMETRY(pyb3_ToHeightField, pyb3HeightField_Type, b3HeightFieldData, "HeightField")
PYB3_TO_GEOMETRY(pyb3_ToCompound,    pyb3Compound_Type,    b3CompoundData,    "Compound")

// (mesh data, scale)
int pyb3_ToMesh(PyObject* value, b3Mesh* out) {
    return pyb3_Pair(value, "a mesh (MeshData, scale)", (int (*)(PyObject*, void*))pyb3_ToMeshData, &out->data,
                     (int (*)(PyObject*, void*))pyb3_ToVec3, &out->scale);
}

// type tables -------------------------------------------------------------------------------------

PyMethodDef* pyb3_Methods(PyMethodDef* a, PyMethodDef* b) {
    size_t na = 0, nb = 0;
    while (a[na].ml_name)
        ++na;
    while (b[nb].ml_name)
        ++nb;
    PyMethodDef* all = PyMem_Calloc(na + nb + 1, sizeof(PyMethodDef));   // lives as long as the type
    if (!all)
        return (PyMethodDef*)PyErr_NoMemory();
    memcpy(all, a, na * sizeof(PyMethodDef));
    memcpy(all + na, b, nb * sizeof(PyMethodDef));
    return all;
}

PyGetSetDef* pyb3_GetSets(PyGetSetDef* a, PyGetSetDef* b) {
    size_t na = 0, nb = 0;
    while (a[na].name)
        ++na;
    while (b[nb].name)
        ++nb;
    PyGetSetDef* all = PyMem_Calloc(na + nb + 1, sizeof(PyGetSetDef));
    if (!all)
        return (PyGetSetDef*)PyErr_NoMemory();
    memcpy(all, a, na * sizeof(PyGetSetDef));
    memcpy(all + na, b, nb * sizeof(PyGetSetDef));
    return all;
}
