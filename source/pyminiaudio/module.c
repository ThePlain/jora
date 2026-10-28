#include <common.h>

static const struct {
    const char* name;
    long        value;
} pyma_Constants[] = {
    {"SOUND_FLAG_STREAM",                MA_SOUND_FLAG_STREAM},
    {"SOUND_FLAG_DECODE",                MA_SOUND_FLAG_DECODE},
    {"SOUND_FLAG_ASYNC",                 MA_SOUND_FLAG_ASYNC},
    {"SOUND_FLAG_WAIT_INIT",             MA_SOUND_FLAG_WAIT_INIT},
    {"SOUND_FLAG_UNKNOWN_LENGTH",        MA_SOUND_FLAG_UNKNOWN_LENGTH},
    {"SOUND_FLAG_LOOPING",               MA_SOUND_FLAG_LOOPING},
    {"SOUND_FLAG_NO_DEFAULT_ATTACHMENT", MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT},
    {"SOUND_FLAG_NO_PITCH",              MA_SOUND_FLAG_NO_PITCH},
    {"SOUND_FLAG_NO_SPATIALIZATION",     MA_SOUND_FLAG_NO_SPATIALIZATION},
    {"PAN_MODE_BALANCE",                 ma_pan_mode_balance},
    {"PAN_MODE_PAN",                     ma_pan_mode_pan},
    {"ATTENUATION_MODEL_NONE",           ma_attenuation_model_none},
    {"ATTENUATION_MODEL_INVERSE",        ma_attenuation_model_inverse},
    {"ATTENUATION_MODEL_LINEAR",         ma_attenuation_model_linear},
    {"ATTENUATION_MODEL_EXPONENTIAL",    ma_attenuation_model_exponential},
    {"POSITIONING_ABSOLUTE",             ma_positioning_absolute},
    {"POSITIONING_RELATIVE",             ma_positioning_relative},
    {"FORMAT_UNKNOWN",                   ma_format_unknown},
    {"FORMAT_U8",                        ma_format_u8},
    {"FORMAT_S16",                       ma_format_s16},
    {"FORMAT_S24",                       ma_format_s24},
    {"FORMAT_S32",                       ma_format_s32},
    {"FORMAT_F32",                       ma_format_f32},
    {"LISTENER_INDEX_CLOSEST",           MA_LISTENER_INDEX_CLOSEST},
    {"MAX_LISTENERS",                    MA_ENGINE_MAX_LISTENERS},
    {NULL},
};

static int pyma_Exec(PyObject* module) {
    if (!pyma_Math && !(pyma_Math = jora_ImportMath()))
        return -1;
    if (!pyma_Error && !(pyma_Error = PyErr_NewExceptionWithDoc("jora.miniaudio.Error",
            "A miniaudio error; its ma_result in .code.", PyExc_RuntimeError, NULL)))
        return -1;
    if (PyModule_AddObjectRef(module, "Error", pyma_Error) < 0 ||
        PyModule_AddStringConstant(module, "VERSION", MA_VERSION_STRING) < 0 ||
        pymaEngine_Define(module) < 0 ||
        pymaListener_Define(module) < 0 ||
        pymaSound_Define(module) < 0)
        return -1;
    for (int i = 0; pyma_Constants[i].name; ++i)
        if (PyModule_AddIntConstant(module, pyma_Constants[i].name, pyma_Constants[i].value) < 0)
            return -1;
    return 0;
}

static PyModuleDef_Slot pyma_Slots[] = {
    {Py_mod_exec, pyma_Exec},
    {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED},
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};

static PyModuleDef pyma_Module = {
    PyModuleDef_HEAD_INIT,
    .m_name  = "jora.miniaudio",
    .m_doc   = "miniaudio 0.11 playback: ma_engine, sounds, groups, listeners. Handles are objects, the rest functions.",
    .m_size  = 0,
    .m_slots = pyma_Slots,
};

PyMODINIT_FUNC PyInit_miniaudio(void) {
    return PyModuleDef_Init(&pyma_Module);
}
