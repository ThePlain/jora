#include <entity.h>

PyTypeObject* pyb3Shape_Type = NULL;

#define PYB3_FAST (PyCFunction)(void (*)(void))

enum { PYB3_SPHERE, PYB3_CAPSULE, PYB3_HULL, PYB3_TRANSFORMED_HULL, PYB3_MESH, PYB3_HEIGHT_FIELD, PYB3_COMPOUND };

static const char* const pyb3_ShapeFactories[] = {
    "create_sphere_shape", "create_capsule_shape", "create_hull_shape", "create_transformed_hull_shape",
    "create_mesh_shape", "create_height_field_shape", "create_compound_shape",
};
static const int pyb3_ShapeArgs[] = {2, 2, 2, 4, 3, 2, 2};

// create_<kind>_shape(body, geometry..., **ShapeDef) -> Shape
static PyObject* pyb3_CreateShape(int kind, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    const char* name = pyb3_ShapeFactories[kind];
    b3BodyId    body;
    if (jora_Positional(name, nargs, pyb3_ShapeArgs[kind], pyb3_ShapeArgs[kind]) < 0 || pyb3_ToBodyId(args[0], &body) < 0)
        return NULL;
    b3ShapeDef  def;
    pyb3Cleanup cleanup = {0};
    PyObject*   keep    = NULL;
    b3ShapeId   id      = b3_nullShapeId;
    if (pyb3_ParseShapeDef(&def, args, nargs, kwnames, &cleanup) < 0)
        goto fail;
    switch (kind) {
        case PYB3_SPHERE: {
            b3Sphere sphere;
            if (pyb3_ToSphere(args[1], &sphere, &cleanup) < 0)
                goto fail;
            id = b3CreateSphereShape(body, &def, &sphere);
            break;
        }
        case PYB3_CAPSULE: {
            b3Capsule capsule;
            if (pyb3_ToCapsule(args[1], &capsule, &cleanup) < 0)
                goto fail;
            id = b3CreateCapsuleShape(body, &def, &capsule);
            break;
        }
        case PYB3_HULL: {
            const b3HullData* hull;
            if (pyb3_ToHull(args[1], &hull) < 0)
                goto fail;
            id = b3CreateHullShape(body, &def, hull);
            break;
        }
        case PYB3_TRANSFORMED_HULL: {
            const b3HullData* hull;
            b3Transform       transform;
            b3Vec3            scale;
            if (pyb3_ToHull(args[1], &hull) < 0 || pyb3_ToTransform(args[2], &transform) < 0 || pyb3_ToVec3(args[3], &scale) < 0)
                goto fail;
            id = b3CreateTransformedHullShape(body, &def, hull, transform, scale);
            break;
        }
        case PYB3_MESH: {
            const b3MeshData* mesh;
            b3Vec3            scale;
            if (pyb3_ToMeshData(args[1], &mesh) < 0 || pyb3_ToVec3(args[2], &scale) < 0)
                goto fail;
            id   = b3CreateMeshShape(body, &def, mesh, scale);
            keep = args[1];
            break;
        }
        case PYB3_HEIGHT_FIELD: {
            const b3HeightFieldData* field;
            if (pyb3_ToHeightField(args[1], &field) < 0)
                goto fail;
            id   = b3CreateHeightFieldShape(body, &def, field);
            keep = args[1];
            break;
        }
        default: {
            const b3CompoundData* compound;
            if (pyb3_ToCompound(args[1], &compound) < 0)
                goto fail;
            id   = b3CreateCompoundShape(body, &def, compound);
            keep = args[1];
            break;
        }
    }
    pyb3_Release(&cleanup);
    if (!b3Shape_IsValid(id)) {
        PyErr_Format(PyExc_ValueError, "%s(): Box3D refused the shape", name);
        return NULL;
    }
    pyb3Entity* shape = pyb3_Adopt(((pyb3Entity*)args[0])->world, pyb3Shape_Type, PYB3_SHAPE);
    if (!shape) {
        b3DestroyShape(id, true);
        return NULL;
    }
    shape->id.shape = id;
    shape->keep     = Py_XNewRef(keep);                     // Box3D reads it for the shape's life
    b3Shape_SetUserData(id, shape);
    return Py_NewRef((PyObject*)shape);
fail:
    pyb3_Release(&cleanup);
    return NULL;
}

#define PYB3_SHAPE_FACTORY(Name, kind)                                                                        \
    static PyObject* Name(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {    \
        return pyb3_CreateShape(kind, args, nargs, kwnames);                                                  \
    }

PYB3_SHAPE_FACTORY(pyb3_CreateSphereShape,          PYB3_SPHERE)
PYB3_SHAPE_FACTORY(pyb3_CreateCapsuleShape,         PYB3_CAPSULE)
PYB3_SHAPE_FACTORY(pyb3_CreateHullShape,            PYB3_HULL)
PYB3_SHAPE_FACTORY(pyb3_CreateTransformedHullShape, PYB3_TRANSFORMED_HULL)
PYB3_SHAPE_FACTORY(pyb3_CreateMeshShape,            PYB3_MESH)
PYB3_SHAPE_FACTORY(pyb3_CreateHeightFieldShape,     PYB3_HEIGHT_FIELD)
PYB3_SHAPE_FACTORY(pyb3_CreateCompoundShape,        PYB3_COMPOUND)

// destroy(update_body_mass=True)
static PyObject* pyb3Shape_Destroy(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    bool update = true;
    if (jora_Positional("destroy", nargs, 0, 1) < 0 || (nargs && pyb3_ToBool(args[0], &update) < 0))
        return NULL;
    pyb3Entity* shape = (pyb3Entity*)self;
    if (shape->world && b3Shape_IsValid(shape->id.shape)) {
        b3ShapeId id = shape->id.shape;
        pyb3_Forget(shape);
        b3DestroyShape(id, update);
    }
    Py_RETURN_NONE;
}

// A copy of the hull (Box3D keeps its own in the world).
static PyObject* pyb3Shape_GetHull(PyObject* self, void* closure) {
    b3ShapeId id;
    if (pyb3_ShapeId(self, &id) < 0)
        return NULL;
    if (b3Shape_GetType(id) != b3_hullShape)
        Py_RETURN_NONE;
    return pyb3_HullTake(b3CloneHull(b3Shape_GetHull(id)));
}

// (MeshData, scale), the data the shape was made with
static PyObject* pyb3Shape_GetMesh(PyObject* self, void* closure) {
    b3ShapeId id;
    if (pyb3_ShapeId(self, &id) < 0)
        return NULL;
    if (b3Shape_GetType(id) != b3_meshShape)
        Py_RETURN_NONE;
    b3Mesh    mesh = b3Shape_GetMesh(id);
    PyObject* data = ((pyb3Entity*)self)->keep;
    return Py_BuildValue("(ON)", data ? data : Py_None, pyb3_FromVec3(mesh.scale));
}

static PyObject* pyb3Shape_GetHeightField(PyObject* self, void* closure) {
    b3ShapeId id;
    if (pyb3_ShapeId(self, &id) < 0)
        return NULL;
    PyObject* data = b3Shape_GetType(id) == b3_heightShape ? ((pyb3Entity*)self)->keep : NULL;
    return Py_NewRef(data ? data : Py_None);
}

// set_mesh(mesh_data, scale): the shape now reads this mesh
static PyObject* pyb3Shape_SetMesh(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3ShapeId         id;
    const b3MeshData* mesh;
    b3Vec3            scale;
    if (pyb3_ShapeId(self, &id) < 0 || jora_Positional("set_mesh", nargs, 2, 2) < 0 || pyb3_ToMeshData(args[0], &mesh) < 0 ||
        pyb3_ToVec3(args[1], &scale) < 0)
        return NULL;
    b3Shape_SetMesh(id, mesh, scale);
    PyObject* old                 = ((pyb3Entity*)self)->keep;
    ((pyb3Entity*)self)->keep     = Py_NewRef(args[0]);
    Py_XDECREF(old);
    Py_RETURN_NONE;
}

static PyObject* pyb3Shape_ContactData(PyObject* self, PyObject* unused) {
    b3ShapeId id;
    if (pyb3_ShapeId(self, &id) < 0)
        return NULL;
    int            capacity = b3Shape_GetContactCapacity(id);
    b3ContactData* data     = PyMem_Calloc((size_t)(capacity > 0 ? capacity : 1), sizeof(b3ContactData));
    if (!data)
        return PyErr_NoMemory();
    int       count  = b3Shape_GetContactData(id, data, capacity);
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

// sensor_overlaps() -> the shapes a sensor shape overlaps
static PyObject* pyb3Shape_SensorOverlaps(PyObject* self, PyObject* unused) {
    b3ShapeId id;
    if (pyb3_ShapeId(self, &id) < 0)
        return NULL;
    if (!b3Shape_IsSensor(id))
        return PyTuple_New(0);
    int        capacity = b3Shape_GetSensorCapacity(id);
    b3ShapeId* visitors = PyMem_Calloc((size_t)(capacity > 0 ? capacity : 1), sizeof(b3ShapeId));
    if (!visitors)
        return PyErr_NoMemory();
    int       count  = b3Shape_GetSensorData(id, visitors, capacity);
    PyObject* result = PyTuple_New(count);
    for (int i = 0; result && i < count; ++i)
        PyTuple_SetItem(result, i, pyb3_FromShape(visitors[i]));
    PyMem_Free(visitors);
    return result;
}

static PyGetSetDef pyb3Shape_GetSet[] = {
    {"hull",         pyb3Shape_GetHull,        NULL, "a copy of the hull, or None",            NULL},
    {"mesh",         pyb3Shape_GetMesh,        NULL, "(MeshData, scale), or None",             NULL},
    {"height_field", pyb3Shape_GetHeightField, NULL, "the HeightField, or None",               NULL},
    {NULL},
};

static PyMethodDef pyb3Shape_Methods[] = {
    {"destroy",         PYB3_FAST pyb3Shape_Destroy, METH_FASTCALL, "destroy(update_body_mass=True)"},
    {"set_mesh",        PYB3_FAST pyb3Shape_SetMesh, METH_FASTCALL, "set_mesh(mesh_data, scale)"},
    {"contact_data",    pyb3Shape_ContactData,       METH_NOARGS,   "contact_data() -> tuple of ContactData"},
    {"sensor_overlaps", pyb3Shape_SensorOverlaps,    METH_NOARGS,   "sensor_overlaps() -> tuple of Shape"},
    {NULL},
};

static PyType_Slot pyb3Shape_Slots[] = {
    PYB3_ENTITY_SLOTS,
    {Py_tp_methods, NULL},
    {Py_tp_getset,  NULL},
    {Py_tp_doc,     "A shape on a body; create_<kind>_shape(body, geometry, **ShapeDef)."},
    {0, NULL},
};

static PyType_Spec pyb3Shape_Spec = {
    .name      = "jora.box3d.Shape",
    .basicsize = sizeof(pyb3Entity),
    .flags     = PYB3_ENTITY_FLAGS,
    .slots     = pyb3Shape_Slots,
};

static PyMethodDef pyb3Shape_Functions[] = {
    {"create_sphere_shape",           PYB3_FAST pyb3_CreateSphereShape,          METH_FASTCALL | METH_KEYWORDS, "create_sphere_shape(body, sphere, **ShapeDef) -> Shape"},
    {"create_capsule_shape",          PYB3_FAST pyb3_CreateCapsuleShape,         METH_FASTCALL | METH_KEYWORDS, "create_capsule_shape(body, capsule, **ShapeDef) -> Shape"},
    {"create_hull_shape",             PYB3_FAST pyb3_CreateHullShape,            METH_FASTCALL | METH_KEYWORDS, "create_hull_shape(body, hull, **ShapeDef) -> Shape"},
    {"create_transformed_hull_shape", PYB3_FAST pyb3_CreateTransformedHullShape, METH_FASTCALL | METH_KEYWORDS, "create_transformed_hull_shape(body, hull, transform, scale, **ShapeDef) -> Shape"},
    {"create_mesh_shape",             PYB3_FAST pyb3_CreateMeshShape,            METH_FASTCALL | METH_KEYWORDS, "create_mesh_shape(body, mesh_data, scale, **ShapeDef) -> Shape"},
    {"create_height_field_shape",     PYB3_FAST pyb3_CreateHeightFieldShape,     METH_FASTCALL | METH_KEYWORDS, "create_height_field_shape(body, height_field, **ShapeDef) -> Shape"},
    {"create_compound_shape",         PYB3_FAST pyb3_CreateCompoundShape,        METH_FASTCALL | METH_KEYWORDS, "create_compound_shape(body, compound, **ShapeDef) -> Shape"},
    {NULL},
};

int pyb3Shape_Define(PyObject* module) {
    if (!pyb3Shape_Type && !(pyb3Shape_Type = pyb3_EntityType(&pyb3Shape_Spec, NULL, pyb3Shape_Methods, pyb3Shape_GenMethods,
                                                              pyb3Shape_GetSet, pyb3Shape_GenGetSet)))
        return -1;
    if (PyModule_AddObjectRef(module, "Shape", (PyObject*)pyb3Shape_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyb3Shape_Functions);
}
