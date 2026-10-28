#include <entity.h>

PyTypeObject* pyb3World_Type = NULL;

#define PYB3_FAST (PyCFunction)(void (*)(void))

// Friction and restitution mixing callbacks get no context: the world stepping with one sits here,
// and the lock lets one such world step at a time.
static pyb3World*         pyb3_Mixing    = NULL;
static PyThread_type_lock pyb3_MixLock   = NULL;

// lifetime -------------------------------------------------------------------------------------

// Every entity loses its id and the world's reference, then the world goes.
static void pyb3World_Release(pyb3World* self) {
    if (!self->alive)
        return;
    while (self->entities)
        pyb3_Forget(self->entities);
    if (b3World_IsValid(self->id))
        b3DestroyWorld(self->id);
    self->alive = false;
}

static int pyb3World_Traverse(PyObject* self, visitproc visit, void* arg) {
    pyb3World* world = (pyb3World*)self;
    Py_VISIT(Py_TYPE(self));
    Py_VISIT(world->data);
    for (int i = 0; i < PYB3_WORLD_CALLBACKS; ++i)
        Py_VISIT(world->callbacks[i]);
    for (pyb3Entity* entity = world->entities; entity; entity = entity->next)
        Py_VISIT((PyObject*)entity);
    return 0;
}

static int pyb3World_Clear(PyObject* self) {
    pyb3World* world = (pyb3World*)self;
    pyb3World_Release(world);
    Py_CLEAR(world->data);
    for (int i = 0; i < PYB3_WORLD_CALLBACKS; ++i)
        Py_CLEAR(world->callbacks[i]);
    return 0;
}

static void pyb3World_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    pyb3World_Clear(self);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

static PyObject* pyb3World_Destroy(PyObject* self, PyObject* unused) {
    pyb3World_Release((pyb3World*)self);
    Py_RETURN_NONE;
}

static PyObject* pyb3World_Repr(PyObject* self) {
    pyb3World* world = (pyb3World*)self;
    if (!world->alive)
        return PyUnicode_FromString("World(destroyed)");
    return PyUnicode_FromFormat("World(%d)", (int)world->id.index1);
}

// create_world(**def)
static PyObject* pyb3_CreateWorld(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    if (jora_Positional("create_world", nargs, 0, 0) < 0)
        return NULL;
    b3WorldDef  def;
    pyb3Cleanup cleanup = {0};
    if (pyb3_ParseWorldDef(&def, args, nargs, kwnames, &cleanup) < 0) {
        pyb3_Release(&cleanup);
        return NULL;
    }
    pyb3World* self = (pyb3World*)PyType_GenericAlloc(pyb3World_Type, 0);
    if (!self) {
        pyb3_Release(&cleanup);
        return NULL;
    }
    self->id = b3CreateWorld(&def);
    pyb3_Release(&cleanup);
    if (!b3World_IsValid(self->id)) {
        Py_DECREF(self);
        PyErr_Format(PyExc_RuntimeError, "no world left: Box3D has at most %d", B3_MAX_WORLDS);
        return NULL;
    }
    self->alive = true;
    b3World_SetUserData(self->id, self);                    // borrowed: the object outlives the id
    return (PyObject*)self;
}

// the step -------------------------------------------------------------------------------------

// step(time_step, sub_step_count=4): the GIL is released while Box3D works.
static PyObject* pyb3World_Step(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId id;
    float     dt    = 0.0f;
    int       steps = 4;
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("step", nargs, 1, 2) < 0 || jora_Float(args[0], &dt) < 0 ||
        (nargs > 1 && jora_Int(args[1], &steps) < 0))
        return NULL;
    pyb3World* world  = (pyb3World*)self;
    bool       mixing = world->callbacks[PYB3_FRICTION] || world->callbacks[PYB3_RESTITUTION];
    Py_INCREF(self);
    Py_BEGIN_ALLOW_THREADS
    if (mixing) {
        PyThread_acquire_lock(pyb3_MixLock, WAIT_LOCK);
        pyb3_Mixing = world;
    }
    b3World_Step(id, dt, steps);
    if (mixing) {
        pyb3_Mixing = NULL;
        PyThread_release_lock(pyb3_MixLock);
    }
    Py_END_ALLOW_THREADS
    Py_DECREF(self);
    if (pyb3_Check() < 0)
        return NULL;
    Py_RETURN_NONE;
}

// events, as records of objects; ids gone since give None ------------------------------------------

#define PYB3_TUPLE(count, items, convert)                                        \
    do {                                                                         \
        result = PyTuple_New(count);                                             \
        for (int i = 0; result && i < (count); ++i) {                            \
            PyObject* item = convert(&(items)[i]);                               \
            if (!item)                                                           \
                Py_CLEAR(result);                                                \
            else                                                                 \
                PyTuple_SetItem(result, i, item);                                \
        }                                                                        \
    } while (0)

static PyObject* pyb3World_BodyEvents(PyObject* self, PyObject* unused) {
    b3WorldId id;
    if (pyb3_WorldId(self, &id) < 0)
        return NULL;
    b3BodyEvents events = b3World_GetBodyEvents(id);
    PyObject*    result;
    PYB3_TUPLE(events.moveCount, events.moveEvents, pyb3_FromBodyMoveEvent);
    return result;
}

static PyObject* pyb3World_SensorEvents(PyObject* self, PyObject* unused) {
    b3WorldId id;
    if (pyb3_WorldId(self, &id) < 0)
        return NULL;
    b3SensorEvents events = b3World_GetSensorEvents(id);
    PyObject*      result;
    PYB3_TUPLE(events.beginCount, events.beginEvents, pyb3_FromSensorBeginTouchEvent);
    PyObject* begin = result;
    if (!begin)
        return NULL;
    PYB3_TUPLE(events.endCount, events.endEvents, pyb3_FromSensorEndTouchEvent);
    return result ? Py_BuildValue("(NN)", begin, result) : (Py_DECREF(begin), NULL);
}

static PyObject* pyb3World_ContactEvents(PyObject* self, PyObject* unused) {
    b3WorldId id;
    if (pyb3_WorldId(self, &id) < 0)
        return NULL;
    b3ContactEvents events = b3World_GetContactEvents(id);
    PyObject*       result;
    PYB3_TUPLE(events.beginCount, events.beginEvents, pyb3_FromContactBeginTouchEvent);
    PyObject* begin = result;
    if (!begin)
        return NULL;
    PYB3_TUPLE(events.endCount, events.endEvents, pyb3_FromContactEndTouchEvent);
    PyObject* end = result;
    if (!end) {
        Py_DECREF(begin);
        return NULL;
    }
    PYB3_TUPLE(events.hitCount, events.hitEvents, pyb3_FromContactHitEvent);
    if (!result) {
        Py_DECREF(begin);
        Py_DECREF(end);
        return NULL;
    }
    return Py_BuildValue("(NNN)", begin, end, result);
}

static PyObject* pyb3_JointOfEvent(const b3JointEvent* event) {
    return pyb3_FromJoint(event->jointId);
}

static PyObject* pyb3World_JointEvents(PyObject* self, PyObject* unused) {
    b3WorldId id;
    if (pyb3_WorldId(self, &id) < 0)
        return NULL;
    b3JointEvents events = b3World_GetJointEvents(id);
    PyObject*     result;
    PYB3_TUPLE(events.count, events.jointEvents, pyb3_JointOfEvent);
    return result;
}

// queries --------------------------------------------------------------------------------------

// The callback of a query; it runs on the caller's thread, the GIL held.
typedef struct {
    PyObject* callable;
    bool      failed;
} pyb3Query;

static bool pyb3_OnOverlap(b3ShapeId shapeId, void* context) {
    pyb3Query* query = context;
    if (query->failed)
        return false;
    PyObject* result = PyObject_CallFunction(query->callable, "N", pyb3_FromShape(shapeId));
    int       go     = result ? PyObject_IsTrue(result) : -1;
    Py_XDECREF(result);
    if (go < 0) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return false;
    }
    return go != 0;
}

static float pyb3_OnCast(b3ShapeId shapeId, b3Pos point, b3Vec3 normal, float fraction, uint64_t material, int triangle,
                         int child, void* context) {
    pyb3Query* query = context;
    if (query->failed)
        return 0.0f;
    PyObject* result = PyObject_CallFunction(query->callable, "NNNdKii", pyb3_FromShape(shapeId), pyb3_FromVec3(point),
                                             pyb3_FromVec3(normal), (double)fraction, (unsigned long long)material,
                                             triangle, child);
    double    clip = result ? PyFloat_AsDouble(result) : -1.0;
    Py_XDECREF(result);
    if (!result || (clip == -1.0 && PyErr_Occurred())) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return 0.0f;
    }
    return (float)clip;
}

static bool pyb3_OnPlanes(b3ShapeId shapeId, const b3PlaneResult* planes, int count, void* context) {
    pyb3Query* query = context;
    if (query->failed)
        return false;
    PyObject* tuple = PyTuple_New(count);
    for (int i = 0; tuple && i < count; ++i) {
        PyObject* plane = pyb3_FromPlaneResult(&planes[i]);
        if (!plane)
            Py_CLEAR(tuple);
        else
            PyTuple_SetItem(tuple, i, plane);
    }
    PyObject* result = tuple ? PyObject_CallFunction(query->callable, "NN", pyb3_FromShape(shapeId), tuple) : NULL;
    int       go     = result ? PyObject_IsTrue(result) : -1;
    Py_XDECREF(result);
    if (go < 0) {
        query->failed = true;
        pyb3_Defer(query->callable);
        return false;
    }
    return go != 0;
}

static int pyb3_Callable(PyObject* value, const char* function) {
    if (PyCallable_Check(value))
        return 0;
    PyErr_Format(PyExc_TypeError, "%s() needs a callable", function);
    return -1;
}

static PyObject* pyb3_Stats(b3TreeStats stats) {
    return pyb3_Check() < 0 ? NULL : pyb3_FromTreeStats(&stats);
}

// overlap_aabb(aabb, filter, callback(shape) -> continue) -> TreeStats
static PyObject* pyb3World_OverlapAABB(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3AABB        box;
    b3QueryFilter filter;
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("overlap_aabb", nargs, 3, 3) < 0 || pyb3_ToAABB(args[0], &box) < 0 ||
        pyb3_ToFilterOrDefault(args[1], &filter) < 0 || pyb3_Callable(args[2], "overlap_aabb") < 0)
        return NULL;
    pyb3Query query = {args[2], false};
    return pyb3_Stats(b3World_OverlapAABB(id, box, filter, pyb3_OnOverlap, &query));
}

// overlap_shape(origin, proxy, filter, callback(shape) -> continue) -> TreeStats
static PyObject* pyb3World_OverlapShape(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin;
    b3ShapeProxy  proxy;
    b3QueryFilter filter;
    pyb3Cleanup   cleanup = {0};
    PyObject*     result  = NULL;
    if (pyb3_WorldId(self, &id) == 0 && jora_Positional("overlap_shape", nargs, 4, 4) == 0 && pyb3_ToVec3(args[0], &origin) == 0 &&
        pyb3_ToProxy(args[1], &proxy, &cleanup) == 0 && pyb3_ToFilterOrDefault(args[2], &filter) == 0 &&
        pyb3_Callable(args[3], "overlap_shape") == 0) {
        pyb3Query query = {args[3], false};
        result          = pyb3_Stats(b3World_OverlapShape(id, origin, &proxy, filter, pyb3_OnOverlap, &query));
    }
    pyb3_Release(&cleanup);
    return result;
}

// cast_ray(origin, translation, filter, callback(shape, point, normal, fraction, material, triangle, child) -> clip)
static PyObject* pyb3World_CastRay(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin, translation;
    b3QueryFilter filter;
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("cast_ray", nargs, 4, 4) < 0 || pyb3_ToVec3(args[0], &origin) < 0 ||
        pyb3_ToVec3(args[1], &translation) < 0 || pyb3_ToFilterOrDefault(args[2], &filter) < 0 ||
        pyb3_Callable(args[3], "cast_ray") < 0)
        return NULL;
    pyb3Query query = {args[3], false};
    return pyb3_Stats(b3World_CastRay(id, origin, translation, filter, pyb3_OnCast, &query));
}

// cast_ray_closest(origin, translation, filter=None) -> RayResult
static PyObject* pyb3World_CastRayClosest(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin, translation;
    b3QueryFilter filter;
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("cast_ray_closest", nargs, 2, 3) < 0 ||
        pyb3_ToVec3(args[0], &origin) < 0 || pyb3_ToVec3(args[1], &translation) < 0 ||
        pyb3_ToFilterOrDefault(nargs > 2 ? args[2] : NULL, &filter) < 0)
        return NULL;
    b3RayResult hit = b3World_CastRayClosest(id, origin, translation, filter);
    return pyb3_FromRayResult(&hit);
}

// cast_shape(origin, proxy, translation, filter, callback) -> TreeStats
static PyObject* pyb3World_CastShape(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin, translation;
    b3ShapeProxy  proxy;
    b3QueryFilter filter;
    pyb3Cleanup   cleanup = {0};
    PyObject*     result  = NULL;
    if (pyb3_WorldId(self, &id) == 0 && jora_Positional("cast_shape", nargs, 5, 5) == 0 && pyb3_ToVec3(args[0], &origin) == 0 &&
        pyb3_ToProxy(args[1], &proxy, &cleanup) == 0 && pyb3_ToVec3(args[2], &translation) == 0 &&
        pyb3_ToFilterOrDefault(args[3], &filter) == 0 && pyb3_Callable(args[4], "cast_shape") == 0) {
        pyb3Query query = {args[4], false};
        result          = pyb3_Stats(b3World_CastShape(id, origin, &proxy, translation, filter, pyb3_OnCast, &query));
    }
    pyb3_Release(&cleanup);
    return result;
}

static bool pyb3_OnMoverFilter(b3ShapeId shapeId, void* context) {
    return pyb3_OnOverlap(shapeId, context);
}

// cast_mover(origin, mover: Capsule, translation, filter=None, callback(shape) -> collide=None) -> fraction
static PyObject* pyb3World_CastMover(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin, translation;
    b3Capsule     mover;
    b3QueryFilter filter;
    pyb3Cleanup   cleanup = {0};
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("cast_mover", nargs, 3, 5) < 0 || pyb3_ToVec3(args[0], &origin) < 0 ||
        pyb3_ToCapsule(args[1], &mover, &cleanup) < 0 || pyb3_ToVec3(args[2], &translation) < 0 ||
        pyb3_ToFilterOrDefault(nargs > 3 ? args[3] : NULL, &filter) < 0)
        return NULL;
    PyObject* callable = nargs > 4 && args[4] != Py_None ? args[4] : NULL;
    if (callable && pyb3_Callable(callable, "cast_mover") < 0)
        return NULL;
    pyb3Query query    = {callable, false};
    float     fraction = b3World_CastMover(id, origin, &mover, translation, filter, callable ? pyb3_OnMoverFilter : NULL,
                                           callable ? &query : NULL);
    return pyb3_Check() < 0 ? NULL : PyFloat_FromDouble(fraction);
}

// collide_mover(origin, mover: Capsule, filter, callback(shape, planes) -> continue)
static PyObject* pyb3World_CollideMover(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    b3WorldId     id;
    b3Vec3        origin;
    b3Capsule     mover;
    b3QueryFilter filter;
    pyb3Cleanup   cleanup = {0};
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("collide_mover", nargs, 4, 4) < 0 || pyb3_ToVec3(args[0], &origin) < 0 ||
        pyb3_ToCapsule(args[1], &mover, &cleanup) < 0 || pyb3_ToFilterOrDefault(args[2], &filter) < 0 ||
        pyb3_Callable(args[3], "collide_mover") < 0)
        return NULL;
    pyb3Query query = {args[3], false};
    b3World_CollideMover(id, origin, &mover, filter, pyb3_OnPlanes, &query);
    if (pyb3_Check() < 0)
        return NULL;
    Py_RETURN_NONE;
}

// explode(**ExplosionDef)
static PyObject* pyb3World_Explode(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    b3WorldId      id;
    b3ExplosionDef def;
    pyb3Cleanup    cleanup = {0};
    if (pyb3_WorldId(self, &id) < 0 || jora_Positional("explode", nargs, 0, 0) < 0 ||
        pyb3_ParseExplosionDef(&def, args, nargs, kwnames, &cleanup) < 0) {
        pyb3_Release(&cleanup);
        return NULL;
    }
    b3World_Explode(id, &def);
    pyb3_Release(&cleanup);
    Py_RETURN_NONE;
}

// step callbacks: maybe on worker threads -----------------------------------------------------------

static bool pyb3_OnCustomFilter(b3ShapeId a, b3ShapeId b, void* context) {
    PyGILState_STATE gil      = PyGILState_Ensure();
    pyb3World*       world    = context;
    PyObject*        callable = world->callbacks[PYB3_CUSTOM_FILTER];
    bool             collide  = true;
    if (callable) {
        PyObject* result = PyObject_CallFunction(callable, "NN", pyb3_FromShape(a), pyb3_FromShape(b));
        int       flag   = result ? PyObject_IsTrue(result) : -1;
        Py_XDECREF(result);
        if (flag < 0)
            pyb3_Defer(callable);
        else
            collide = flag != 0;
    }
    PyGILState_Release(gil);
    return collide;
}

static bool pyb3_OnPreSolve(b3ShapeId a, b3ShapeId b, b3Pos point, b3Vec3 normal, void* context) {
    PyGILState_STATE gil      = PyGILState_Ensure();
    pyb3World*       world    = context;
    PyObject*        callable = world->callbacks[PYB3_PRE_SOLVE];
    bool             enable   = true;
    if (callable) {
        PyObject* result = PyObject_CallFunction(callable, "NNNN", pyb3_FromShape(a), pyb3_FromShape(b),
                                                 pyb3_FromVec3(point), pyb3_FromVec3(normal));
        int       flag   = result ? PyObject_IsTrue(result) : -1;
        Py_XDECREF(result);
        if (flag < 0)
            pyb3_Defer(callable);
        else
            enable = flag != 0;
    }
    PyGILState_Release(gil);
    return enable;
}

static float pyb3_Mix(int which, float a, uint64_t materialA, float b, uint64_t materialB, float fallback) {
    PyGILState_STATE gil      = PyGILState_Ensure();
    PyObject*        callable = pyb3_Mixing ? pyb3_Mixing->callbacks[which] : NULL;
    float            mixed    = fallback;
    if (callable) {
        PyObject* result = PyObject_CallFunction(callable, "dKdK", (double)a, (unsigned long long)materialA, (double)b,
                                                 (unsigned long long)materialB);
        double    value  = result ? PyFloat_AsDouble(result) : -1.0;
        Py_XDECREF(result);
        if (!result || (value == -1.0 && PyErr_Occurred()))
            pyb3_Defer(callable);
        else
            mixed = (float)value;
    }
    PyGILState_Release(gil);
    return mixed;
}

static float pyb3_OnFriction(float a, uint64_t materialA, float b, uint64_t materialB) {
    return pyb3_Mix(PYB3_FRICTION, a, materialA, b, materialB, sqrtf(a * b));
}

static float pyb3_OnRestitution(float a, uint64_t materialA, float b, uint64_t materialB) {
    return pyb3_Mix(PYB3_RESTITUTION, a, materialA, b, materialB, a > b ? a : b);
}

static PyObject* pyb3World_GetCallback(PyObject* self, void* closure) {
    PyObject* callable = ((pyb3World*)self)->callbacks[(intptr_t)closure];
    return Py_NewRef(callable ? callable : Py_None);
}

static int pyb3World_SetCallback(PyObject* self, PyObject* value, void* closure) {
    b3WorldId id;
    if (pyb3_WorldId(self, &id) < 0)
        return -1;
    if (value && value != Py_None && !PyCallable_Check(value)) {
        PyErr_SetString(PyExc_TypeError, "a callback is a callable or None");
        return -1;
    }
    pyb3World* world = (pyb3World*)self;
    int        which = (int)(intptr_t)closure;
    bool       on    = value && value != Py_None;
    PyObject*  old   = world->callbacks[which];
    world->callbacks[which] = on ? Py_NewRef(value) : NULL;
    Py_XDECREF(old);
    switch (which) {
        case PYB3_CUSTOM_FILTER: b3World_SetCustomFilterCallback(id, on ? pyb3_OnCustomFilter : NULL, on ? world : NULL); break;
        case PYB3_PRE_SOLVE:     b3World_SetPreSolveCallback(id, on ? pyb3_OnPreSolve : NULL, on ? world : NULL); break;
        case PYB3_FRICTION:      b3World_SetFrictionCallback(id, on ? pyb3_OnFriction : NULL); break;
        case PYB3_RESTITUTION:   b3World_SetRestitutionCallback(id, on ? pyb3_OnRestitution : NULL); break;
    }
    return 0;
}

static PyObject* pyb3World_GetData(PyObject* self, void* closure) {
    PyObject* data = ((pyb3World*)self)->data;
    return Py_NewRef(data ? data : Py_None);
}

static int pyb3World_SetData(PyObject* self, PyObject* value, void* closure) {
    PyObject* old             = ((pyb3World*)self)->data;
    ((pyb3World*)self)->data  = value && value != Py_None ? Py_NewRef(value) : NULL;
    Py_XDECREF(old);
    return 0;
}

static PyObject* pyb3World_GetValid(PyObject* self, void* closure) {
    pyb3World* world = (pyb3World*)self;
    return PyBool_FromLong(world->alive && b3World_IsValid(world->id));
}

static PyGetSetDef pyb3World_GetSet[] = {
    {"data",                   pyb3World_GetData,     pyb3World_SetData,     "anything of the caller's", NULL},
    {"valid",                  pyb3World_GetValid,    NULL,                  "False once destroyed",     NULL},
    {"custom_filter_callback", pyb3World_GetCallback, pyb3World_SetCallback, "callable(shape_a, shape_b) -> collide", (void*)PYB3_CUSTOM_FILTER},
    {"pre_solve_callback",     pyb3World_GetCallback, pyb3World_SetCallback, "callable(shape_a, shape_b, point, normal) -> enable", (void*)PYB3_PRE_SOLVE},
    {"friction_callback",      pyb3World_GetCallback, pyb3World_SetCallback, "callable(friction_a, material_a, friction_b, material_b) -> friction", (void*)PYB3_FRICTION},
    {"restitution_callback",   pyb3World_GetCallback, pyb3World_SetCallback, "callable(restitution_a, material_a, restitution_b, material_b) -> restitution", (void*)PYB3_RESTITUTION},
    {NULL},
};

static PyMethodDef pyb3World_Methods[] = {
    {"destroy",          pyb3World_Destroy,                   METH_NOARGS,  "destroy(): every body, shape and joint goes with it"},
    {"step",             PYB3_FAST pyb3World_Step,            METH_FASTCALL, "step(time_step, sub_step_count=4)"},
    {"body_events",      pyb3World_BodyEvents,                METH_NOARGS,  "body_events() -> tuple of BodyMoveEvent"},
    {"sensor_events",    pyb3World_SensorEvents,              METH_NOARGS,  "sensor_events() -> (begin, end)"},
    {"contact_events",   pyb3World_ContactEvents,             METH_NOARGS,  "contact_events() -> (begin, end, hit)"},
    {"joint_events",     pyb3World_JointEvents,               METH_NOARGS,  "joint_events() -> tuple of Joint past their force or torque threshold"},
    {"overlap_aabb",     PYB3_FAST pyb3World_OverlapAABB,     METH_FASTCALL, "overlap_aabb(aabb, filter, callback(shape) -> continue) -> TreeStats"},
    {"overlap_shape",    PYB3_FAST pyb3World_OverlapShape,    METH_FASTCALL, "overlap_shape(origin, proxy, filter, callback(shape) -> continue) -> TreeStats"},
    {"cast_ray",         PYB3_FAST pyb3World_CastRay,         METH_FASTCALL, "cast_ray(origin, translation, filter, callback(...) -> clip) -> TreeStats"},
    {"cast_ray_closest", PYB3_FAST pyb3World_CastRayClosest,  METH_FASTCALL, "cast_ray_closest(origin, translation, filter=None) -> RayResult"},
    {"cast_shape",       PYB3_FAST pyb3World_CastShape,       METH_FASTCALL, "cast_shape(origin, proxy, translation, filter, callback(...) -> clip) -> TreeStats"},
    {"cast_mover",       PYB3_FAST pyb3World_CastMover,       METH_FASTCALL, "cast_mover(origin, mover, translation, filter=None, callback=None) -> fraction"},
    {"collide_mover",    PYB3_FAST pyb3World_CollideMover,    METH_FASTCALL, "collide_mover(origin, mover, filter, callback(shape, planes) -> continue)"},
    {"explode",          PYB3_FAST pyb3World_Explode,         METH_FASTCALL | METH_KEYWORDS, "explode(**ExplosionDef)"},
    {NULL},
};

static PyType_Slot pyb3World_Slots[] = {
    {Py_tp_dealloc,  pyb3World_Del},
    {Py_tp_traverse, pyb3World_Traverse},
    {Py_tp_clear,    pyb3World_Clear},
    {Py_tp_repr,     pyb3World_Repr},
    {Py_tp_methods,  NULL},
    {Py_tp_getset,   NULL},
    {Py_tp_doc,      "A simulation world; create_world(**WorldDef). It owns its bodies, shapes and joints."},
    {0, NULL},
};

static PyType_Spec pyb3World_Spec = {
    .name      = "jora.box3d.World",
    .basicsize = sizeof(pyb3World),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyb3World_Slots,
};

static PyMethodDef pyb3World_Functions[] = {
    {"create_world", PYB3_FAST pyb3_CreateWorld, METH_FASTCALL | METH_KEYWORDS, "create_world(**WorldDef) -> World"},
    {NULL},
};

int pyb3World_Define(PyObject* module) {
    if (!pyb3_MixLock && !(pyb3_MixLock = PyThread_allocate_lock())) {
        PyErr_NoMemory();
        return -1;
    }
    if (!pyb3World_Type) {
        PyMethodDef* methods = pyb3_Methods(pyb3World_Methods, pyb3World_GenMethods);
        PyGetSetDef* getset  = methods ? pyb3_GetSets(pyb3World_GetSet, pyb3World_GenGetSet) : NULL;
        if (!getset)
            return -1;
        for (PyType_Slot* slot = pyb3World_Slots; slot->slot; ++slot) {
            if (slot->slot == Py_tp_methods)
                slot->pfunc = methods;
            else if (slot->slot == Py_tp_getset)
                slot->pfunc = getset;
        }
        if (!(pyb3World_Type = (PyTypeObject*)PyType_FromSpec(&pyb3World_Spec)))
            return -1;
    }
    if (PyModule_AddObjectRef(module, "World", (PyObject*)pyb3World_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyb3World_Functions);
}
