#include <entity.h>

PyTypeObject* pyb3Body_Type = NULL;

#define PYB3_FAST (PyCFunction)(void (*)(void))

// create_body(world, **BodyDef) -> Body
static PyObject* pyb3_CreateBody(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    b3WorldId   world;
    b3BodyDef   def;
    pyb3Cleanup cleanup = {0};
    if (jora_Positional("create_body", nargs, 1, 1) < 0 || jora_Instance("create_body", 1, args[0], pyb3World_Type) < 0 ||
        pyb3_WorldId(args[0], &world) < 0)
        return NULL;
    if (pyb3_ParseBodyDef(&def, args, nargs, kwnames, &cleanup) < 0) {
        pyb3_Release(&cleanup);
        return NULL;
    }
    pyb3Entity* body = pyb3_Adopt((pyb3World*)args[0], pyb3Body_Type, PYB3_BODY);
    if (!body) {
        pyb3_Release(&cleanup);
        return NULL;
    }
    body->id.body = b3CreateBody(world, &def);
    pyb3_Release(&cleanup);
    b3Body_SetUserData(body->id.body, body);
    return Py_NewRef((PyObject*)body);
}

// destroy(): its shapes and joints go too
static PyObject* pyb3Body_Destroy(PyObject* self, PyObject* unused) {
    pyb3Entity* body = (pyb3Entity*)self;
    if (body->world && b3Body_IsValid(body->id.body)) {
        b3BodyId id = body->id.body;
        pyb3_ForgetBody(id);
        b3DestroyBody(id);
    }
    Py_RETURN_NONE;
}

static PyObject* pyb3Body_GetShapes(PyObject* self, void* closure) {
    b3BodyId id;
    if (pyb3_BodyId(self, &id) < 0)
        return NULL;
    int        count  = b3Body_GetShapeCount(id);
    b3ShapeId* shapes = PyMem_Calloc((size_t)(count > 0 ? count : 1), sizeof(b3ShapeId));
    if (!shapes)
        return PyErr_NoMemory();
    count            = b3Body_GetShapes(id, shapes, count);
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i)
        PyTuple_SetItem(result, i, pyb3_FromShape(shapes[i]));
    PyMem_Free(shapes);
    return result;
}

static PyObject* pyb3Body_GetJoints(PyObject* self, void* closure) {
    b3BodyId id;
    if (pyb3_BodyId(self, &id) < 0)
        return NULL;
    int        count  = b3Body_GetJointCount(id);
    b3JointId* joints = PyMem_Calloc((size_t)(count > 0 ? count : 1), sizeof(b3JointId));
    if (!joints)
        return PyErr_NoMemory();
    count            = b3Body_GetJoints(id, joints, count);
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i)
        PyTuple_SetItem(result, i, pyb3_FromJoint(joints[i]));
    PyMem_Free(joints);
    return result;
}

// contact_data() -> tuple of ContactData: the touching contacts of the body
static PyObject* pyb3Body_ContactData(PyObject* self, PyObject* unused) {
    b3BodyId id;
    if (pyb3_BodyId(self, &id) < 0)
        return NULL;
    int            capacity = b3Body_GetContactCapacity(id);
    b3ContactData* data     = PyMem_Calloc((size_t)(capacity > 0 ? capacity : 1), sizeof(b3ContactData));
    if (!data)
        return PyErr_NoMemory();
    int       count  = b3Body_GetContactData(id, data, capacity);
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i) {
        PyObject* item = pyb3_FromContactData(&data[i]);
        if (!item)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, item);
    }
    PyMem_Free(data);
    return result;
}

// The body's own transform unless one is given (a body transform the query should use instead).
static int pyb3_BodyTransform(b3BodyId id, PyObject* value, b3WorldTransform* out) {
    if (!value || value == Py_None) {
        *out = b3Body_GetTransform(id);
        return 0;
    }
    return pyb3_ToTransform(value, out);
}

// cast_ray(origin, translation, filter=None, max_fraction=1, body_transform=None) -> BodyCastResult
static PyObject* pyb3Body_CastRay(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3BodyId         id;
    b3Vec3           origin, translation;
    b3QueryFilter    filter;
    float            fraction = 1.0f;
    b3WorldTransform transform;
    if (pyb3_BodyId(self, &id) < 0 || jora_Positional("cast_ray", nargs, 2, 5) < 0 || pyb3_ToVec3(args[0], &origin) < 0 ||
        pyb3_ToVec3(args[1], &translation) < 0 || pyb3_ToFilterOrDefault(nargs > 2 ? args[2] : NULL, &filter) < 0 ||
        (nargs > 3 && jora_Float(args[3], &fraction) < 0) || pyb3_BodyTransform(id, nargs > 4 ? args[4] : NULL, &transform) < 0)
        return NULL;
    b3BodyCastResult result = b3Body_CastRay(id, origin, translation, filter, fraction, transform);
    return pyb3_FromBodyCastResult(&result);
}

// cast_shape(origin, proxy, translation, filter=None, max_fraction=1, can_encroach=False, body_transform=None)
static PyObject* pyb3Body_CastShape(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3BodyId         id;
    b3Vec3           origin, translation;
    b3ShapeProxy     proxy;
    b3QueryFilter    filter;
    float            fraction = 1.0f;
    bool             encroach = false;
    b3WorldTransform transform;
    pyb3Cleanup      cleanup = {0};
    PyObject*        result  = NULL;
    if (pyb3_BodyId(self, &id) == 0 && jora_Positional("cast_shape", nargs, 3, 7) == 0 && pyb3_ToVec3(args[0], &origin) == 0 &&
        pyb3_ToProxy(args[1], &proxy, &cleanup) == 0 && pyb3_ToVec3(args[2], &translation) == 0 &&
        pyb3_ToFilterOrDefault(nargs > 3 ? args[3] : NULL, &filter) == 0 && (nargs <= 4 || jora_Float(args[4], &fraction) == 0) &&
        (nargs <= 5 || pyb3_ToBool(args[5], &encroach) == 0) && pyb3_BodyTransform(id, nargs > 6 ? args[6] : NULL, &transform) == 0) {
        b3BodyCastResult hit = b3Body_CastShape(id, origin, &proxy, translation, filter, fraction, encroach, transform);
        result               = pyb3_FromBodyCastResult(&hit);
    }
    pyb3_Release(&cleanup);
    return result;
}

// overlap_shape(origin, proxy, filter=None, body_transform=None) -> bool
static PyObject* pyb3Body_OverlapShape(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3BodyId         id;
    b3Vec3           origin;
    b3ShapeProxy     proxy;
    b3QueryFilter    filter;
    b3WorldTransform transform;
    pyb3Cleanup      cleanup = {0};
    PyObject*        result  = NULL;
    if (pyb3_BodyId(self, &id) == 0 && jora_Positional("overlap_shape", nargs, 2, 4) == 0 && pyb3_ToVec3(args[0], &origin) == 0 &&
        pyb3_ToProxy(args[1], &proxy, &cleanup) == 0 && pyb3_ToFilterOrDefault(nargs > 2 ? args[2] : NULL, &filter) == 0 &&
        pyb3_BodyTransform(id, nargs > 3 ? args[3] : NULL, &transform) == 0)
        result = PyBool_FromLong(b3Body_OverlapShape(id, origin, &proxy, filter, transform));
    pyb3_Release(&cleanup);
    return result;
}

// collide_mover(origin, mover: Capsule, filter=None, body_transform=None) -> tuple of BodyPlaneResult
static PyObject* pyb3Body_CollideMover(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    enum { CAPACITY = 64 };
    b3BodyId          id;
    b3Vec3            origin;
    b3Capsule         mover;
    b3QueryFilter     filter;
    b3WorldTransform  transform;
    b3BodyPlaneResult planes[CAPACITY];
    pyb3Cleanup       cleanup = {0};
    if (pyb3_BodyId(self, &id) < 0 || jora_Positional("collide_mover", nargs, 2, 4) < 0 || pyb3_ToVec3(args[0], &origin) < 0 ||
        pyb3_ToCapsule(args[1], &mover, &cleanup) < 0 || pyb3_ToFilterOrDefault(nargs > 2 ? args[2] : NULL, &filter) < 0 ||
        pyb3_BodyTransform(id, nargs > 3 ? args[3] : NULL, &transform) < 0)
        return NULL;
    int       count  = b3Body_CollideMover(id, planes, CAPACITY, origin, &mover, filter, transform);
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i) {
        PyObject* item = pyb3_FromBodyPlaneResult(&planes[i]);
        if (!item)
            Py_CLEAR(result);
        else
            PyTuple_SetItem(result, i, item);
    }
    return result;
}

static PyGetSetDef pyb3Body_GetSet[] = {
    {"shapes", pyb3Body_GetShapes, NULL, "the body's shapes", NULL},
    {"joints", pyb3Body_GetJoints, NULL, "the joints on the body", NULL},
    {NULL},
};

static PyMethodDef pyb3Body_Methods[] = {
    {"destroy",       pyb3Body_Destroy,                METH_NOARGS,   "destroy(): its shapes and joints go too"},
    {"contact_data",  pyb3Body_ContactData,            METH_NOARGS,   "contact_data() -> tuple of ContactData"},
    {"cast_ray",      PYB3_FAST pyb3Body_CastRay,      METH_FASTCALL, "cast_ray(origin, translation, filter=None, max_fraction=1, body_transform=None) -> BodyCastResult"},
    {"cast_shape",    PYB3_FAST pyb3Body_CastShape,    METH_FASTCALL, "cast_shape(origin, proxy, translation, filter=None, max_fraction=1, can_encroach=False, body_transform=None) -> BodyCastResult"},
    {"overlap_shape", PYB3_FAST pyb3Body_OverlapShape, METH_FASTCALL, "overlap_shape(origin, proxy, filter=None, body_transform=None) -> bool"},
    {"collide_mover", PYB3_FAST pyb3Body_CollideMover, METH_FASTCALL, "collide_mover(origin, mover, filter=None, body_transform=None) -> tuple of BodyPlaneResult"},
    {NULL},
};

static PyType_Slot pyb3Body_Slots[] = {
    PYB3_ENTITY_SLOTS,
    {Py_tp_methods, NULL},
    {Py_tp_getset,  NULL},
    {Py_tp_doc,     "A rigid body; create_body(world, **BodyDef)."},
    {0, NULL},
};

static PyType_Spec pyb3Body_Spec = {
    .name      = "jora.box3d.Body",
    .basicsize = sizeof(pyb3Entity),
    .flags     = PYB3_ENTITY_FLAGS,
    .slots     = pyb3Body_Slots,
};

static PyMethodDef pyb3Body_Functions[] = {
    {"create_body", PYB3_FAST pyb3_CreateBody, METH_FASTCALL | METH_KEYWORDS, "create_body(world, **BodyDef) -> Body"},
    {NULL},
};

int pyb3Body_Define(PyObject* module) {
    if (!pyb3Body_Type && !(pyb3Body_Type = pyb3_EntityType(&pyb3Body_Spec, NULL, pyb3Body_Methods, pyb3Body_GenMethods,
                                                            pyb3Body_GetSet, pyb3Body_GenGetSet)))
        return -1;
    if (PyModule_AddObjectRef(module, "Body", (PyObject*)pyb3Body_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyb3Body_Functions);
}
