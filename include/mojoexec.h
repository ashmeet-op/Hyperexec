//
// Created by maks on 30.06.2026.
//

#include <stdbool.h>
#include <stdio.h>

#ifndef POJAVLAUNCHER_MOJOEXEC_H
#define POJAVLAUNCHER_MOJOEXEC_H


typedef struct {
    int force_gles_context;
    int override_major_version;
    int disp_width;
    int disp_height;
    float disp_hz;
} mojoexec_renderspec_t;

extern mojoexec_renderspec_t mojoexec_renderspec;
extern const char* mojoexec_native_dir;
void* mojoexec_acq_vulkan_handle(void);
void* mojoexec_acq_egl_handle(void);
void* mojoexec_acq_gl_handle(void);
void* mojoexec_acq_gles_handle(void);
void mojoexec_make_bigcore_affine(void);
bool mojoexec_start_horizon_engine(void* native_window, const char* config_path);

FILE* mojoexec_acq_qglconfig_handle(const char* mode);

#endif //POJAVLAUNCHER_MOJOEXEC_H
