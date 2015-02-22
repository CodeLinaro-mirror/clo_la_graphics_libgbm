//******************************************************************************************************************************
// Copyright (c) 2014 Qualcomm Technologies, Inc.  All Rights Reserved.
// Qualcomm Technologies Proprietary and Confidential.
//******************************************************************************************************************************

#ifndef GBMMSM_PRIV_H_
#define GBMMSM_PRIV_H_

/**
 * \file gbm_priv.h
 * \brief: Internal header file only to be internally by gbm
 */

//#include <config.h>
#include <stdint.h>
#include <stddef.h>
#include <gbm.h>

struct gbm_device {
   int fd;
   const char *name;
   unsigned int refcount;
   void (*destroy)(struct gbm_device *gbm);
   int (*is_format_supported)(struct gbm_device *gbm,
                              uint32_t format,
                              uint32_t usage);
   struct gbm_bo *(*bo_create)(struct gbm_device *gbm,
                               uint32_t width, uint32_t height,
                               uint32_t format,
                               uint32_t usage);
    struct gbm_bo *(*bo_import)(struct gbm_device *gbm, uint32_t type,
                               void *buffer, uint32_t usage);
   struct gbm_surface *(*surface_create)(struct gbm_device *gbm,
                                         uint32_t width, uint32_t height,
                                         uint32_t format, uint32_t flags);
};

enum gbm_bo_state{
    GBM_BO_STATE_FREE = 0,
    GBM_BO_STATE_INUSE_BY_COMPOSITOR,
    GBM_BO_STATE_INUSE_BY_GPU,
    GBM_BO_STATE_NEW_FRONT_BUFFER,
};

#ifndef ALLOCATE_SURFACE_BO_AT_CREATION
enum surface_bo_slot_state{
    SURFACE_BOSLOT_STATE_FREE = 0,
    SURFACE_BOSLOT_STATE_INUSE_BY_COMPOSITOR,
    SURFACE_BOSLOT_STATE_HAS_NEW_FRONT_BUFFER,
};
#endif

/**
 * The allocated buffer object.
 *
 * The members in this structure should not be accessed directly.
 */
struct gbm_bo {
   uint32_t width;
   uint32_t height;
   uint32_t stride;
   uint32_t format;
   union gbm_bo_handle handle;
   int (*bo_write)(struct gbm_bo *bo, const void *buf, size_t data);
   int (*bo_get_fd)(struct gbm_bo *bo);
   struct gbm_device* (*bo_get_device)(struct gbm_bo *bo);
   void (*bo_destroy)(struct gbm_bo *bo);
   void *user_data;
   void (*destroy_user_data)(struct gbm_bo *, void *);
};

struct gbm_surface {
   uint32_t width;
   uint32_t height;
   uint32_t format;
   uint32_t flags;
   void (*surface_release_buffer)(struct gbm_surface *surface,
                                  struct gbm_bo *bo);
   int (*surface_has_free_buffers)(struct gbm_surface *surface);
   void (*surface_destroy)(struct gbm_surface *surface);
   struct gbm_bo* (*surface_lock_front_buffer)(struct gbm_surface *surface);
};

struct gbm_backendpriv{
   const char *backend_name;
   struct gbm_device *(*create_device)(int fd);
};

struct gbm_backendpriv *msmgbm_get_priv();

//#ifdef __cplusplus
//}
//#endif
#endif //GBMMSM_PRIV_H_
