//******************************************************************************************************************************
// Copyright (c) 2014 Qualcomm Technologies, Inc.  All Rights Reserved.
// Qualcomm Technologies Proprietary and Confidential.
//******************************************************************************************************************************

#ifndef GBMMSM_EGL_PRIV_H_
#define GBMMSM_EGL_PRIV_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * \file gbm_egl.h
 * \brief Interface for EGL
 */
#include <stdint.h>
#include <stddef.h>
#include <gbm.h>

/* Desc:
  * Returns magic number required for authentication on success
  * Returns -1 on failure
  *
  */
unsigned int msmgbm_device_get_magic(struct gbm_device *dev);

/* Desc:Verifies if device is allocated by MSM GBM backend
  * Returns 1 if device is valide otherwise returns 0
  *
  */
int msmgbm_validate_device(struct gbm_device *dev);

/* Desc:Verifies if surface is allocated by MSM GBM backend
  * Returns 1 if surface is valide otherwise returns 0
  *
  */
int  msmgbm_validate_surface(struct gbm_surface *surf);

/* Desc:
  * Returns format of the gbm_surface on success
  * Returns 0 on failure
  *
  */
uint32_t msmgbm_surface_get_format(struct gbm_surface *surf);

/* Desc:
  * Returns width of the gbm_surface on success
  * Returns 0 on failure
  *
  */
uint32_t msmgbm_surface_get_width(struct gbm_surface *surf);

/* Desc:
  * Returns height of the gbm_surface on success
  * Returns 0 on failure
  *
  */
uint32_t msmgbm_surface_get_height(struct gbm_surface *surf);

/* Desc:
  * Returns bo which can be used as front buffer on success
  * Returns Null on failure
  *
  */
struct gbm_bo* msmgbm_surface_get_free_bo(struct gbm_surface *surf);

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int msmgbm_surface_set_front_bo(struct gbm_surface *surf, struct gbm_bo *gbo);

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
void * msmgbm_bo_cpu_map(struct gbm_bo *gbo);

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int msmgbm_bo_cpu_unmap(struct gbm_bo *gbo);

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
void* msmgbm_bo_gpu_map(struct gbm_bo *gbo);

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int msmgbm_bo_gpu_unmap(struct gbm_bo *gbo);

/* Desc:
  * Returns BO size on success
  * Returns -1 on failure
  *
  */
size_t msmgbm_bo_get_size(struct gbm_bo *bo);


#define GBM_BO_PREP_READ        0x01
#define GBM_BO_PREP_WRITE       0x02
#define GBM_BO_NOSYNC           0x04

/* Desc: Called before any CPU acess, required to maintiain cache consistency
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int msmgbm_cpu_prep(struct gbm_bo *bo, uint32_t operation);

/* Desc: Called after any CPU acess, required to maintiain cache consistency
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int  msmgbm_cpu_fini(struct gbm_bo *bo);

/* Desc:
  * Returns DRM device name on success
  * Returns Null on failure
  *
  */
const char*  msmgbm_get_drm_device_name();

/* Desc:
  * Returns 0 on success
  * Returns -1 on failure
  *
  */
int  msmgbm_device_authenticate_magic(struct gbm_device *dev, uint32_t magic);


/* Desc:
  * Returns imported BO pointer on success
  * Returns NULL on failure
  *
  */
struct gbm_bo* msmgbm_bo_import_from_name(struct gbm_device *dev, unsigned int name);


/* Desc:
  * Returns global name on success
  * Returns -1 on failure
  *
  */
int msmgbm_bo_get_name(struct gbm_bo* bo);

//Todo: Add more API based on EGL subdriver requirement

#ifdef __cplusplus
}
#endif
#endif //GBMMSM_EGL_PRIV_H_
