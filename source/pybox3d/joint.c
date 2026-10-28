#include <entity.h>

PyTypeObject* pyb3Joint_Type     = NULL;
PyTypeObject* pyb3JointKinds[9]  = {NULL};

#define PYB3_FAST (PyCFunction)(void (*)(void))

static PyMethodDef pyb3_NoMethods[] = {{NULL}};
static PyGetSetDef pyb3_NoGetSet[]  = {{NULL}};

// One factory per kind: the definition parser, the create function, the kind's type.
#define PYB3_JOINT_FACTORY(Name, Def, Parse, Create, Kind, Label)                                              \
    static PyObject* Name(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {     \
        b3WorldId   world;                                                                                     \
        Def         def;                                                                                       \
        pyb3Cleanup cleanup = {0};                                                                             \
        if (jora_Positional(Label, nargs, 1, 1) < 0 || jora_Instance(Label, 1, args[0], pyb3World_Type) < 0 || \
            pyb3_WorldId(args[0], &world) < 0)                                                                 \
            return NULL;                                                                                       \
        if (Parse(&def, args, nargs, kwnames, &cleanup) < 0) {                                                 \
            pyb3_Release(&cleanup);                                                                            \
            return NULL;                                                                                       \
        }                                                                                                      \
        pyb3_Release(&cleanup);                                                                                \
        if (B3_IS_NULL(def.base.bodyIdA) || B3_IS_NULL(def.base.bodyIdB)) {                                    \
            PyErr_Format(PyExc_TypeError, "%s() needs body_a and body_b", Label);                             \
            return NULL;                                                                                       \
        }                                                                                                      \
        pyb3Entity* joint = pyb3_Adopt((pyb3World*)args[0], pyb3JointKinds[Kind], PYB3_JOINT);                \
        if (!joint)                                                                                            \
            return NULL;                                                                                       \
        joint->id.joint = Create(world, &def);                                                                 \
        b3Joint_SetUserData(joint->id.joint, joint);                                                           \
        return Py_NewRef((PyObject*)joint);                                                                    \
    }

PYB3_JOINT_FACTORY(pyb3_CreateParallelJoint,  b3ParallelJointDef,  pyb3_ParseParallelJointDef,  b3CreateParallelJoint,  b3_parallelJoint,  "create_parallel_joint")
PYB3_JOINT_FACTORY(pyb3_CreateDistanceJoint,  b3DistanceJointDef,  pyb3_ParseDistanceJointDef,  b3CreateDistanceJoint,  b3_distanceJoint,  "create_distance_joint")
PYB3_JOINT_FACTORY(pyb3_CreateFilterJoint,    b3FilterJointDef,    pyb3_ParseFilterJointDef,    b3CreateFilterJoint,    b3_filterJoint,    "create_filter_joint")
PYB3_JOINT_FACTORY(pyb3_CreateMotorJoint,     b3MotorJointDef,     pyb3_ParseMotorJointDef,     b3CreateMotorJoint,     b3_motorJoint,     "create_motor_joint")
PYB3_JOINT_FACTORY(pyb3_CreatePrismaticJoint, b3PrismaticJointDef, pyb3_ParsePrismaticJointDef, b3CreatePrismaticJoint, b3_prismaticJoint, "create_prismatic_joint")
PYB3_JOINT_FACTORY(pyb3_CreateRevoluteJoint,  b3RevoluteJointDef,  pyb3_ParseRevoluteJointDef,  b3CreateRevoluteJoint,  b3_revoluteJoint,  "create_revolute_joint")
PYB3_JOINT_FACTORY(pyb3_CreateSphericalJoint, b3SphericalJointDef, pyb3_ParseSphericalJointDef, b3CreateSphericalJoint, b3_sphericalJoint, "create_spherical_joint")
PYB3_JOINT_FACTORY(pyb3_CreateWeldJoint,      b3WeldJointDef,      pyb3_ParseWeldJointDef,      b3CreateWeldJoint,      b3_weldJoint,      "create_weld_joint")
PYB3_JOINT_FACTORY(pyb3_CreateWheelJoint,     b3WheelJointDef,     pyb3_ParseWheelJointDef,     b3CreateWheelJoint,     b3_wheelJoint,     "create_wheel_joint")

// destroy(wake_attached=True)
static PyObject* pyb3Joint_Destroy(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    bool wake = true;
    if (jora_Positional("destroy", nargs, 0, 1) < 0 || (nargs && pyb3_ToBool(args[0], &wake) < 0))
        return NULL;
    pyb3Entity* joint = (pyb3Entity*)self;
    if (joint->world && b3Joint_IsValid(joint->id.joint)) {
        b3JointId id = joint->id.joint;
        pyb3_Forget(joint);
        b3DestroyJoint(id, wake);
    }
    Py_RETURN_NONE;
}

static PyMethodDef pyb3Joint_Methods[] = {
    {"destroy", PYB3_FAST pyb3Joint_Destroy, METH_FASTCALL, "destroy(wake_attached=True)"},
    {NULL},
};

static PyType_Slot pyb3Joint_Slots[] = {
    PYB3_ENTITY_SLOTS,
    {Py_tp_methods, NULL},
    {Py_tp_getset,  NULL},
    {Py_tp_doc,     "A joint between two bodies; one subtype per kind, create_<kind>_joint(world, body_a=, body_b=, ...)."},
    {0, NULL},
};

static PyType_Spec pyb3Joint_Spec = {
    .name      = "jora.box3d.Joint",
    .basicsize = sizeof(pyb3Entity),
    .flags     = PYB3_ENTITY_FLAGS | Py_TPFLAGS_BASETYPE,
    .slots     = pyb3Joint_Slots,
};

// The kinds, in b3JointType order.
#define PYB3_KIND_SPEC(Var, Name)                                    \
    static PyType_Slot Var##_Slots[] = {                             \
        PYB3_ENTITY_SLOTS,                                           \
        {Py_tp_methods, NULL},                                       \
        {Py_tp_getset,  NULL},                                       \
        {0, NULL},                                                   \
    };                                                               \
    static PyType_Spec Var##_Spec = {                                \
        .name  = "jora.box3d." Name,                                 \
        .flags = PYB3_ENTITY_FLAGS,                                  \
        .slots = Var##_Slots,                                        \
    };

PYB3_KIND_SPEC(pyb3ParallelJoint,  "ParallelJoint")
PYB3_KIND_SPEC(pyb3DistanceJoint,  "DistanceJoint")
PYB3_KIND_SPEC(pyb3FilterJoint,    "FilterJoint")
PYB3_KIND_SPEC(pyb3MotorJoint,     "MotorJoint")
PYB3_KIND_SPEC(pyb3PrismaticJoint, "PrismaticJoint")
PYB3_KIND_SPEC(pyb3RevoluteJoint,  "RevoluteJoint")
PYB3_KIND_SPEC(pyb3SphericalJoint, "SphericalJoint")
PYB3_KIND_SPEC(pyb3WeldJoint,      "WeldJoint")
PYB3_KIND_SPEC(pyb3WheelJoint,     "WheelJoint")

static struct {
    PyType_Spec* spec;
    const char*  name;
    PyMethodDef* methods;
    PyGetSetDef* getset;
} pyb3_Kinds[9] = {
    {&pyb3ParallelJoint_Spec,  "ParallelJoint",  pyb3ParallelJoint_GenMethods,  pyb3ParallelJoint_GenGetSet},
    {&pyb3DistanceJoint_Spec,  "DistanceJoint",  pyb3DistanceJoint_GenMethods,  pyb3DistanceJoint_GenGetSet},
    {&pyb3FilterJoint_Spec,    "FilterJoint",    pyb3_NoMethods,                pyb3_NoGetSet},
    {&pyb3MotorJoint_Spec,     "MotorJoint",     pyb3MotorJoint_GenMethods,     pyb3MotorJoint_GenGetSet},
    {&pyb3PrismaticJoint_Spec, "PrismaticJoint", pyb3PrismaticJoint_GenMethods, pyb3PrismaticJoint_GenGetSet},
    {&pyb3RevoluteJoint_Spec,  "RevoluteJoint",  pyb3RevoluteJoint_GenMethods,  pyb3RevoluteJoint_GenGetSet},
    {&pyb3SphericalJoint_Spec, "SphericalJoint", pyb3SphericalJoint_GenMethods, pyb3SphericalJoint_GenGetSet},
    {&pyb3WeldJoint_Spec,      "WeldJoint",      pyb3WeldJoint_GenMethods,      pyb3WeldJoint_GenGetSet},
    {&pyb3WheelJoint_Spec,     "WheelJoint",     pyb3WheelJoint_GenMethods,     pyb3WheelJoint_GenGetSet},
};

static PyMethodDef pyb3Joint_Functions[] = {
    {"create_parallel_joint",  PYB3_FAST pyb3_CreateParallelJoint,  METH_FASTCALL | METH_KEYWORDS, "create_parallel_joint(world, **ParallelJointDef) -> ParallelJoint"},
    {"create_distance_joint",  PYB3_FAST pyb3_CreateDistanceJoint,  METH_FASTCALL | METH_KEYWORDS, "create_distance_joint(world, **DistanceJointDef) -> DistanceJoint"},
    {"create_filter_joint",    PYB3_FAST pyb3_CreateFilterJoint,    METH_FASTCALL | METH_KEYWORDS, "create_filter_joint(world, **FilterJointDef) -> FilterJoint"},
    {"create_motor_joint",     PYB3_FAST pyb3_CreateMotorJoint,     METH_FASTCALL | METH_KEYWORDS, "create_motor_joint(world, **MotorJointDef) -> MotorJoint"},
    {"create_prismatic_joint", PYB3_FAST pyb3_CreatePrismaticJoint, METH_FASTCALL | METH_KEYWORDS, "create_prismatic_joint(world, **PrismaticJointDef) -> PrismaticJoint"},
    {"create_revolute_joint",  PYB3_FAST pyb3_CreateRevoluteJoint,  METH_FASTCALL | METH_KEYWORDS, "create_revolute_joint(world, **RevoluteJointDef) -> RevoluteJoint"},
    {"create_spherical_joint", PYB3_FAST pyb3_CreateSphericalJoint, METH_FASTCALL | METH_KEYWORDS, "create_spherical_joint(world, **SphericalJointDef) -> SphericalJoint"},
    {"create_weld_joint",      PYB3_FAST pyb3_CreateWeldJoint,      METH_FASTCALL | METH_KEYWORDS, "create_weld_joint(world, **WeldJointDef) -> WeldJoint"},
    {"create_wheel_joint",     PYB3_FAST pyb3_CreateWheelJoint,     METH_FASTCALL | METH_KEYWORDS, "create_wheel_joint(world, **WheelJointDef) -> WheelJoint"},
    {NULL},
};

int pyb3Joint_Define(PyObject* module) {
    if (!pyb3Joint_Type && !(pyb3Joint_Type = pyb3_EntityType(&pyb3Joint_Spec, NULL, pyb3Joint_Methods, pyb3Joint_GenMethods,
                                                              pyb3_NoGetSet, pyb3Joint_GenGetSet)))
        return -1;
    if (PyModule_AddObjectRef(module, "Joint", (PyObject*)pyb3Joint_Type) < 0)
        return -1;
    for (int i = 0; i < 9; ++i) {
        if (!pyb3JointKinds[i] && !(pyb3JointKinds[i] = pyb3_EntityType(pyb3_Kinds[i].spec, (PyObject*)pyb3Joint_Type,
                                                                         pyb3_NoMethods, pyb3_Kinds[i].methods, pyb3_NoGetSet,
                                                                         pyb3_Kinds[i].getset)))
            return -1;
        if (PyModule_AddObjectRef(module, pyb3_Kinds[i].name, (PyObject*)pyb3JointKinds[i]) < 0)
            return -1;
    }
    return PyModule_AddFunctions(module, pyb3Joint_Functions);
}
