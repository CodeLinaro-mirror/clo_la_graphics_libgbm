//******************************************************************************************************************************
// Copyright (c) 2014 Qualcomm Technologies, Inc.  All Rights Reserved.
// Qualcomm Technologies Proprietary and Confidential.
//******************************************************************************************************************************

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/types.h>
#include <time.h>
#include "xf86drmMode.h"
#include <drm/msm_drm.h>
#include <gbm_priv.h>
#include <gbm_egl.h>
#include <msmgbm.h>

#define DRM_DEVICE_NAME "/dev/dri/card0"
#define ALIGN(x, align) (((x) + ((align)-1)) & ~((align)-1))

static inline
struct msmgbm_device * to_msmgbm_device(struct gbm_device *dev)
{
    return (struct msmgbm_device *)dev;
}

static inline
struct msmgbm_bo * to_msmgbm_bo(struct gbm_bo *bo)
{
    return (struct msmgbm_bo *)bo;
}

static inline
struct msmgbm_surface * to_msmgbm_surface(struct gbm_surface*surf)
{
    return (struct msmgbm_surface *)surf;
}

static int
msmgbm_bo_get_fd(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    if(msm_gbm_bo!=NULL){
        return msm_gbm_bo->device->fd;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
    return 0;
    }
}

static struct gbm_device*
msmgbm_bo_get_device(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    if(msm_gbm_bo!=NULL){
        return &msm_gbm_bo->device->base;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return NULL;
    }
}

static int
msmgbm_bo_write(struct gbm_bo *bo, const void *buf, size_t count)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
   int mappedNow =0;

    if((msm_gbm_bo!=NULL) && (buf != NULL)){
        if(msm_gbm_bo->usage & GBM_BO_USE_WRITE) {

            if(count <=0 || count > msm_gbm_bo->size){
                fprintf(stderr,"%s(%d): Invalid count bytes (%d)\n",__func__,__LINE__,count);
                return -1;
            }

            if(msm_gbm_bo->cpuaddr == NULL)
            {
                if(msmgbm_bo_cpu_map(bo) == NULL){
                     fprintf(stderr,"%s(%d): Unable to Map to CPU, cannot write to BO\n",__func__,__LINE__);
                     return -1;
                }
                mappedNow =1;
            }
            //Write to BO
            memcpy(msm_gbm_bo->cpuaddr, buf, count);

            if(mappedNow){ //Unmap BO, if we mapped it.
                msmgbm_bo_cpu_unmap(bo);
            }

            return 0;
        }
        else {
            fprintf(stderr,"%s(%d): Operation not allowed\n",__func__,__LINE__);
        }
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo or buffer pointer\n",__func__,__LINE__);
    }

    return -1;
}


static void
msmgbm_bo_destroy(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    struct drm_gem_close gemclose;
   int ret =0;

    if(msm_gbm_bo!=NULL){
        if(msm_gbm_bo->gpuaddr)
            msmgbm_bo_gpu_unmap(bo);

        if(msm_gbm_bo->cpuaddr)
            msmgbm_bo_cpu_unmap(bo);

       memset(&gemclose, 0, sizeof(gemclose));
       gemclose.handle = msm_gbm_bo->base.handle.u32;

       ret =  ioctl(msm_gbm_bo->device->fd, DRM_IOCTL_GEM_CLOSE, &gemclose);

       if(ret){
           fprintf(stderr,"%s(%d): GEM CLOSE failed on BO(%x), error = %d\n",__func__,__LINE__,bo,ret);
           ret = -1;
       }

       free(msm_gbm_bo);
       msm_gbm_bo = NULL;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
    }
   return;
}
/*************************
 * GetFormatBpp(uint_32 format)
 *
 * returns number of bytes for a supported format
 * returns 0 for unsupported format
 *************************/
static int GetFormatBpp(uint32_t format)
{
   switch(format)
   {
        case GBM_FORMAT_RGB565:
            return 2;
        case GBM_FORMAT_RGB888:
            return 3;
        case GBM_FORMAT_RGBA8888:
        case GBM_FORMAT_RGBX8888:
        case GBM_FORMAT_XRGB8888:
        case GBM_FORMAT_ARGB8888:
            return 4;
        default:
            return 0;
   }
   return 0;
}

static int IsFormatSupported(uint32_t format)
{
    int is_supported;

    switch(format)
    {
        case GBM_FORMAT_RGB565:
        case GBM_FORMAT_RGB888:
        case GBM_FORMAT_RGBA8888:
        case GBM_FORMAT_RGBX8888:
        case GBM_FORMAT_XRGB8888:
        case GBM_FORMAT_ARGB8888:
            is_supported = 1;
            break;
        default:
            is_supported = 0;
    }

    return is_supported;
}

static int
is_format_rgb(uint32_t format)
{
    int result;

    switch(format)
    {
        case GBM_FORMAT_RGB565:
        case GBM_FORMAT_RGB888:
        case GBM_FORMAT_RGBA8888:
        case GBM_FORMAT_RGBX8888:
        case GBM_FORMAT_XRGB8888:
        case GBM_FORMAT_ARGB8888:
            result = 1;
            break;
        default:
            result = 0;
            break;
    }

    return result;
}

static uint32_t
get_aligned_width(uint32_t format, uint32_t width)
{
    uint32_t aligned_width = width;

    if (is_format_rgb(format) == 1)
    {
        aligned_width = ALIGN(width, 32);
    }

    return aligned_width;
}

static uint32_t
get_aligned_height(uint32_t format, uint32_t height)
{
    uint32_t aligned_height = height;

    return aligned_height;
}

static struct gbm_bo *
msmgbm_bo_create(struct gbm_device *gbm,
              uint32_t width, uint32_t height,
              uint32_t format, uint32_t usage)
{
   int ret = 0;
   uint32_t aligned_width = get_aligned_width(format, width);
   uint32_t aligned_height = get_aligned_height(format, height);
   uint32_t bo_handles[4] = {0};
   uint32_t pitches[4] = {0};
   uint32_t offsets[4] = {0};
   uint32_t flags = 0;
   uint32_t Bpp = 0;
   struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);
   struct gbm_bo *gbmbo = NULL;
   struct msmgbm_bo *msm_gbmbo = NULL;
   struct drm_msm_gem_new gemnew_req;

    if(msm_dev == NULL){
         fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(width  <= 0 || height <=0){
        fprintf(stderr,"%s(%d): INVALID width or height\n",__func__,__LINE__);
        return NULL;
    }
    memset(&gemnew_req, 0, sizeof(gemnew_req));

    if(IsFormatSupported(format) == 1)
    {
        Bpp = GetFormatBpp(format);
    }
    else
    {
        return NULL;

    }

    gemnew_req.size =  aligned_width * aligned_height * Bpp;
    gemnew_req.flags = MSM_BO_WC;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_MSM_GEM_NEW, &gemnew_req);

    if (ret) {
        fprintf(stderr,"%s(%d): GEM INFO failed on device(%x), error = %d\n",__func__,__LINE__,msm_dev,ret);
        return NULL;;
    }

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

     if (msm_gbmbo == NULL) {
          fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
          return NULL;
     }

     gbmbo =  &msm_gbmbo->base;
     gbmbo->format = format;
     gbmbo ->handle.u32 = gemnew_req.handle;
     gbmbo->height = height;
     gbmbo->width = width;
     gbmbo->stride = aligned_width*Bpp;
     gbmbo->bo_destroy = msmgbm_bo_destroy;
     gbmbo->bo_get_fd= msmgbm_bo_get_fd;
     gbmbo->bo_get_device = msmgbm_bo_get_device;
     gbmbo->bo_write = msmgbm_bo_write;
     msm_gbmbo->device = msm_dev;
     msm_gbmbo->current_state =  GBM_BO_STATE_FREE;
     msm_gbmbo->size = gbmbo->stride * aligned_height;
     msm_gbmbo->magic = QCMAGIC;
     msm_gbmbo->usage = usage;

     bo_handles[0] = msm_gbmbo->base.handle.u32;
     pitches[0]    = gbmbo->stride;

     ret = drmModeAddFB2(msm_dev->fd, width, height, format, bo_handles, pitches, offsets, &msm_gbmbo->fbid, flags);
     if (ret) {
        fprintf(stderr,"%s(%d): drmModeAddFB2 failed on device(%x), error = %d\n",__func__,__LINE__,msm_dev,ret);
       return NULL;
     }

    return gbmbo;
}

struct gbm_bo *
msmgbm_bo_import_fd(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    struct drm_prime_handle gemimport_req;
    int fd = (int)buffer;
    int ret = 0;

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(fd <=0)
    {
        fprintf(stderr,"%s(%d): INVALID File descriptor(%d)\n",__func__,__LINE__, fd);
        return NULL;
    }

    memset(&gemimport_req, 0, sizeof(gemimport_req));
    gemimport_req.fd = fd;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &gemimport_req);

    if (ret != 0){
        fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",__func__,__LINE__,msm_dev,ret);
        return NULL;
    }

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo =  &msm_gbmbo->base;
    gbmbo ->handle.u32 = gemimport_req.handle;
    gbmbo->bo_destroy = msmgbm_bo_destroy;
    gbmbo->bo_get_fd= msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write = msmgbm_bo_write;
    msm_gbmbo->device = msm_dev;
    msm_gbmbo->current_state =  GBM_BO_STATE_FREE;
    msm_gbmbo->magic = QCMAGIC;

    return gbmbo;
}


#ifdef BUILD_HAS_WAYLAND_SUPPORT
#include <wayland-server.h>
#include "waylandeglbufferinfo.h"
#endif

struct gbm_bo *
msmgbm_bo_import_wl_buffer(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    struct gbm_bo *imported_bo = NULL;

#ifdef BUILD_HAS_WAYLAND_SUPPORT
    struct wl_resource* resource = NULL;
    struct WaylandEglBufferInfo *buffer_info = NULL;
    struct gbm_device* gbm_dev = &(msm_dev->base);

    resource = (struct wl_resource*)(buffer);
    if (resource == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer\n",__func__,__LINE__);
        return NULL;
    }
    buffer_info = wl_resource_get_user_data(resource);
    if (buffer_info == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer\n",__func__,__LINE__);
        return NULL;
    }

    imported_bo = msmgbm_bo_import_from_name(gbm_dev, buffer_info->name);

    imported_bo->format = buffer_info->format;
    imported_bo->height = buffer_info->height;
    imported_bo->width = buffer_info->width;
    imported_bo->stride = buffer_info->stride0;
#else
    fprintf(stderr,"GBM_BO_IMPORT_WL_BUFFER not supported\n");
#endif

    return imported_bo;
}

struct gbm_bo *
msmgbm_bo_import_egl_image(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    //TODO: Need to know how to get either a name or FD for this egl image
    fprintf(stderr,"GBM_BO_IMPORT_EGL_IMAGE not supported\n");
    return NULL;
}

struct gbm_bo *
msmgbm_bo_import(struct gbm_device *gbm,
              uint32_t type, void *buffer, uint32_t usage)
{
     struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

     switch(type){
     case GBM_BO_IMPORT_FD:
         return msmgbm_bo_import_fd(msm_dev,buffer,usage);
         break;
     case GBM_BO_IMPORT_WL_BUFFER:
         return msmgbm_bo_import_wl_buffer(msm_dev,buffer,  usage);
         break;
     case GBM_BO_IMPORT_EGL_IMAGE:
        return msmgbm_bo_import_egl_image(msm_dev,buffer, usage);
        break;
     default:
         fprintf(stderr,"%s(%d): Invalid buffer type (%d), error = %d\n",__func__,__LINE__,type);
         return NULL;
     }
}

#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
static void free_surface_bo(struct msmgbm_surface *surf, int num_bo_to_free)
{
    int index;
    for(index =0; index < num_bo_to_free; index++) {
        if(surf->bo[index] != NULL){
            gbm_bo_destroy(&surf->bo[index]->base);
            surf->bo[index] = NULL;
        }
    }
}
#endif

static void
msmgbm_surface_destroy(struct gbm_surface *surf)
{
    struct msmgbm_surface *msm_gbm_surf = to_msmgbm_surface(surf);

    if(msm_gbm_surf!=NULL){
#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
        free_surface_bo(msm_gbm_surf, NUM_BACK_BUFFERS);
#endif
        free(msm_gbm_surf);
        msm_gbm_surf = NULL;
    }
    else {
         fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }

    return;
}

static struct gbm_bo *
msmgbm_surface_lock_front_buffer(struct gbm_surface *surf)
{
    struct msmgbm_surface *msm_gbm_surface = to_msmgbm_surface(surf);
    int index;

    if(msm_gbm_surface != NULL)
    {
#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
        for(index =0; index < NUM_BACK_BUFFERS; index++)
        {
            if((msm_gbm_surface->bo[index]!= NULL) &&(msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_NEW_FRONT_BUFFER))
            {
                msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_INUSE_BY_COMPOSITOR;;
                return &msm_gbm_surface->bo[index]->base;
            }
        }
        fprintf(stderr,"%s(%d):No Front BO found\n",__func__,__LINE__);
#else
        for(index =0; index < NUM_BACK_BUFFERS; index++)
        {
            if((msm_gbm_surface->bo_slot[index] == SURFACE_BOSLOT_STATE_HAS_NEW_FRONT_BUFFER) && \
                (msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_NEW_FRONT_BUFFER))
            {
                msm_gbm_surface->bo_slot[index] =  SURFACE_BOSLOT_STATE_INUSE_BY_COMPOSITOR;
                msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_INUSE_BY_COMPOSITOR;
                return  &msm_gbm_surface->bo[index]->base;
            }
        }
        fprintf(stderr,"%s(%d):No Front BO found\n",__func__,__LINE__);
#endif
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }
    return NULL;
}

static void
msmgbm_surface_release_buffer(struct gbm_surface *surf, struct gbm_bo *bo)
{
    struct msmgbm_surface *msm_gbm_surf = to_msmgbm_surface(surf);
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    int index =0;

    if((msm_gbm_surf == NULL) || (msm_gbm_bo == NULL)) {
         fprintf(stderr,"%s(%d): Invalid surface or BO pointer\n",__func__,__LINE__);
         return;
    }

#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
    for(index=0;index < NUM_BACK_BUFFERS;index++)
    {
        if((msm_gbm_surf->bo[index] != NULL) && \
                   (msm_gbm_surf->bo[index] == msm_gbm_bo) && \
                   (msm_gbm_surf->bo[index]->current_state == GBM_BO_STATE_INUSE_BY_COMPOSITOR)) //Not sure if this check is necessary
        {
           // BO will be destroyed when surface is destroyed, just set BO state to Free.
           msm_gbm_surf->bo[index]->current_state = GBM_BO_STATE_FREE;
           return;
        }
    }
    fprintf(stderr,"%s(%d):Invalid Input BO, BO is not locked\n",__func__,__LINE__);
#else
    for(index=0;index < NUM_BACK_BUFFERS;index++)
    {
        if((msm_gbm_surf->bo_slot[index] == SURFACE_BOSLOT_STATE_INUSE_BY_COMPOSITOR) && \
            (msm_gbm_surf->bo[index]->current_state == GBM_BO_STATE_INUSE_BY_COMPOSITOR)) //Not sure if this check is necessary
        {
            msm_gbm_surf->bo_slot[index] = SURFACE_BOSLOT_STATE_FREE;
            msm_gbm_surf->bo[index] = NULL;
            return;
        }
    }
   fprintf(stderr,"%s(%d):Invalid Input BO, BO is not locked\n",__func__,__LINE__);
#endif
}

static int
msmgbm_surface_has_free_buffers(struct gbm_surface *surf)
{
    struct msmgbm_surface *msm_gbm_surface = to_msmgbm_surface(surf);
    int index;

    if(msm_gbm_surface != NULL){
#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
        for(index =0; index < NUM_BACK_BUFFERS; index++) {
            if((msm_gbm_surface->bo[index]!= NULL) &&(msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_FREE)){
                 return 1;
            }
        }
#else
        for(index =0; index < NUM_BACK_BUFFERS; index++) {
            if(msm_gbm_surface->bo_slot[index] == SURFACE_BOSLOT_STATE_FREE){
                return 1;
            }
        }
#endif
    }
    else {
         fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }
    return 0;
}

static struct gbm_surface *
msmgbm_surface_create(struct gbm_device *gbm,
                                                 uint32_t width, uint32_t height,
                                                 uint32_t format, uint32_t flags)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);
    struct gbm_surface *gsurf = NULL;
    struct msmgbm_surface*msm_gbmsurf = NULL;
#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
    int index;
    int usage = GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING;
#endif

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(width  <= 0 || height <=0){
        fprintf(stderr,"%s(%d): INVALID width or height\n",__func__,__LINE__);
        return NULL;
    }

    msm_gbmsurf = (struct msmgbm_surface *)calloc(1, sizeof(struct msmgbm_surface));

    if (msm_gbmsurf == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate Surface OoM\n",__func__,__LINE__);
        return NULL;
    }

    gsurf = &msm_gbmsurf->base;
    gsurf->format = format;
    gsurf->height = height;
    gsurf->width = width;
    gsurf->surface_destroy = msmgbm_surface_destroy;
    gsurf->surface_has_free_buffers =  msmgbm_surface_has_free_buffers;
    gsurf->surface_release_buffer = msmgbm_surface_release_buffer;
    gsurf->surface_lock_front_buffer = msmgbm_surface_lock_front_buffer;

    msm_gbmsurf->device = msm_dev;
    msm_gbmsurf->magic = QCMAGIC;

#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
    for(index =0; index < NUM_BACK_BUFFERS; index++) {
       msm_gbmsurf->bo[index] = to_msmgbm_bo(msmgbm_bo_create( gbm, width, height, format, usage));
       if(msm_gbmsurf->bo[index] == NULL){
           fprintf(stderr,"%s(%d): Unable to create Surface BO %d\n",__func__,__LINE__, index);
           free_surface_bo(msm_gbmsurf, index);
           return NULL;
       }
    }
#endif
    return gsurf;
}

uint32_t
msmgbm_surface_get_format(struct gbm_surface* surf)
{
    struct msmgbm_surface* msm_surf = to_msmgbm_surface(surf);

    if(msm_surf != NULL && msm_surf->magic == QCMAGIC){
        return surf->format;
    }
    else {
        fprintf(stderr,"%s(%d): Invalid GBM surface\n",__func__,__LINE__);
    }
}

uint32_t
msmgbm_surface_get_width(struct gbm_surface* surf)
{
    struct msmgbm_surface* msm_surf = to_msmgbm_surface(surf);

    if(msm_surf != NULL && msm_surf->magic == QCMAGIC){
        return surf->width;
    }
    else {
        fprintf(stderr,"%s(%d): Invalid GBM surface\n",__func__,__LINE__);
    }
}

uint32_t
msmgbm_surface_get_height(struct gbm_surface* surf)
{
    struct msmgbm_surface* msm_surf = to_msmgbm_surface(surf);

    if(msm_surf != NULL && msm_surf->magic == QCMAGIC){
        return surf->height;
    }
    else {
        fprintf(stderr,"%s(%d): Invalid GBM surface\n",__func__,__LINE__);
    }
}

static int
msmgbm_device_is_format_supported(struct gbm_device *gbm,
                               uint32_t format, uint32_t usage)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);

    if(msm_dev != NULL){
        if(IsFormatSupported(format))
            return 1;
    }
    else {
         fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
    }
    return 0;
}

static void
msmgbm_device_destroy(struct gbm_device *gbm)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);

    if(msm_dev != NULL){
        free(msm_dev);
        msm_dev = NULL;
    }
    else {
         fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
    }
    return;
}

static struct gbm_device *
msmgbm_device_create(int fd)
{
    struct gbm_device *gbmdevice = NULL;
    struct msmgbm_device *msm_gbmdevice =  NULL;

    msm_gbmdevice = (struct msmgbm_device *)calloc(1,sizeof(struct msmgbm_device));

    if (msm_gbmdevice == NULL) {
        return NULL;
    }

    gbmdevice =  &msm_gbmdevice->base;
    gbmdevice->fd = fd;
    gbmdevice->destroy = msmgbm_device_destroy;
    gbmdevice->is_format_supported = msmgbm_device_is_format_supported;
    gbmdevice->bo_create = msmgbm_bo_create;
    gbmdevice->bo_import = msmgbm_bo_import;
    gbmdevice->surface_create = msmgbm_surface_create;
    msm_gbmdevice->fd = fd;
    msm_gbmdevice->magic = QCMAGIC;

    return gbmdevice;
}

struct gbm_backendpriv msm_priv = {
   .backend_name = "msm_drm", //As this will be using MSM DRM
   .create_device = msmgbm_device_create,
};

struct gbm_backendpriv *msmgbm_get_priv()
{
    return &msm_priv;
}

unsigned int msmgbm_device_get_magic(struct gbm_device *dev)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device( dev);

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return -1;
    }
    else
    {
        drm_auth_t auth;
        int ret  =0;
        ret = ioctl(msm_dev->fd, DRM_IOCTL_GET_MAGIC, &auth);
        if (ret)
        {
            fprintf(stderr,"%s(%d): GET_MAGIC failed for device (%x), error = %d\n",__func__,__LINE__,msm_dev,ret);
            return -1;
        }
        return auth.magic;
    }
}

int msmgbm_surface_set_front_bo(struct gbm_surface *surf, struct gbm_bo *bo)
{
    struct msmgbm_surface*msm_gbm_surface = to_msmgbm_surface(surf);
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    int index;

    if(msm_gbm_bo!=NULL ||msm_gbm_surface !=NULL )
    {
#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
        for(index =0; index < NUM_BACK_BUFFERS; index++)
        {
            if((msm_gbm_surface->bo[index]!= NULL) && \
                 (msm_gbm_surface->bo[index] == msm_gbm_bo)  && \
                 (msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_INUSE_BY_GPU))
            {
                     msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_NEW_FRONT_BUFFER;
                     return 0;
            }
        }
        fprintf(stderr,"%s(%d): INVALID BO, Passed BO was not obtained using msmgbm_surface_get_free_bo\n",__func__,__LINE__);
        return -1;
#else
        for(index =0; index < NUM_BACK_BUFFERS; index++)
        {
            if(msm_gbm_surface->bo_slot[index] == SURFACE_BOSLOT_STATE_FREE)
            {
                msm_gbm_surface->bo_slot[index] = SURFACE_BOSLOT_STATE_HAS_NEW_FRONT_BUFFER;
                msm_gbm_surface->bo[index] = msm_gbm_bo;
                msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_NEW_FRONT_BUFFER;
                return 0;
            }
        }
        fprintf(stderr,"%s(%d): NO Free BO slot found!!\n",__func__,__LINE__);
       return -1;
#endif
    }
    else
    {
         fprintf(stderr,"%s(%d): INVALID BO or Surface pointer\n",__func__,__LINE__);
         return -1;
    }
}

#ifdef ALLOCATE_SURFACE_BO_AT_CREATION
struct gbm_bo* msmgbm_surface_get_free_bo(struct gbm_surface *surf)
{
    struct msmgbm_surface *msm_gbm_surface = to_msmgbm_surface(surf);
    int index;

    if(msm_gbm_surface != NULL)
    {
            for(index =0; index < NUM_BACK_BUFFERS; index++)
            {
                if((msm_gbm_surface->bo[index]!= NULL) && \
                    (msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_FREE))
                {
                    msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_INUSE_BY_GPU;
                    return &msm_gbm_surface->bo[index]->base;
                }
            }
            fprintf(stderr,"%s(%d): NO Free BO found!!\n",__func__,__LINE__);
    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }
    return NULL;
}
#else
struct gbm_bo* msmgbm_surface_get_free_bo(struct gbm_surface *surf)
{
     fprintf(stderr,"%s(%d): This API is not supported.\n",__func__,__LINE__);
     return NULL;
}
#endif

void* msmgbm_bo_cpu_map(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    struct drm_msm_gem_info gem_info_req;
    int ret = 0;
    if(msm_gbm_bo!=NULL)
    {
       if(msm_gbm_bo->cpuaddr)
       {
            return msm_gbm_bo->cpuaddr;
       }

       memset(&gem_info_req, 0, sizeof(gem_info_req));
       gem_info_req.handle = msm_gbm_bo->base.handle.u32;

       ret = ioctl(msm_gbm_bo->device->fd, DRM_IOCTL_MSM_GEM_INFO, &gem_info_req);
       if (ret)
       {
           fprintf(stderr,"%s(%d): GEM INFO failed on BO(%x), error = %d\n",__func__,__LINE__,bo,ret);
           return NULL;
       }

       msm_gbm_bo->gpuaddr = gem_info_req.offset;
       msm_gbm_bo->offset = msm_gbm_bo->gpuaddr;
       msm_gbm_bo->cpuaddr = mmap(0, msm_gbm_bo->size, PROT_READ | PROT_WRITE, MAP_SHARED,
                      msm_gbm_bo->device->fd, msm_gbm_bo->offset);

        if(msm_gbm_bo->cpuaddr == ((void *)-1))
        {
              msm_gbm_bo->cpuaddr = NULL;
              fprintf(stderr,"%s(%d): CPU MAP FAILED for BO(%x)\n",__func__,__LINE__,bo);
        }

    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        msm_gbm_bo->cpuaddr = NULL;;
    }

    return msm_gbm_bo->cpuaddr;
}

int msmgbm_bo_cpu_unmap(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    if(msm_gbm_bo!=NULL)
    {
        if (msm_gbm_bo->cpuaddr != NULL)
        {
            munmap((void *)msm_gbm_bo->cpuaddr, msm_gbm_bo->size);
        }

        msm_gbm_bo->cpuaddr = NULL;
        return 0;
    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return -1;
    }
}

void* msmgbm_bo_gpu_map(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    struct drm_msm_gem_info gem_info_req;
    int ret = 0;

    if(msm_gbm_bo!=NULL)
    {
        if(msm_gbm_bo->gpuaddr)
        {
             return (void*)msm_gbm_bo->gpuaddr;
        }

        memset(&gem_info_req, 0, sizeof(gem_info_req));
        gem_info_req.handle = msm_gbm_bo->base.handle.u32;

        ret = ioctl(msm_gbm_bo->device->fd, DRM_IOCTL_MSM_GEM_INFO, &gem_info_req);

        if (ret) {
            fprintf(stderr,"%s(%d): GEM INFO failed on BO(%x), error = %d\n",__func__,__LINE__,bo,ret);
            return NULL;
        }

        msm_gbm_bo->gpuaddr = gem_info_req.offset;
        msm_gbm_bo->offset =  msm_gbm_bo->gpuaddr;
        msm_gbm_bo->cpuaddr = mmap(0, msm_gbm_bo->size, PROT_READ | PROT_WRITE, MAP_SHARED,
                                                     msm_gbm_bo->device->fd, msm_gbm_bo->offset);

        if(msm_gbm_bo->cpuaddr == ((void *)-1))
        {
             msm_gbm_bo->cpuaddr = NULL;
             fprintf(stderr,"%s(%d): CPU MAP FAILED for BO(%x)\n",__func__,__LINE__,bo);
        }
    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        msm_gbm_bo->gpuaddr = 0;
    }

    return (void *)msm_gbm_bo->gpuaddr;
}

int msmgbm_bo_gpu_unmap(struct gbm_bo *bo)
{
    // BO will be unmapped from GPU MMU after GEM CLOSE. Silent return
    return 0;
}

size_t msmgbm_bo_get_size(struct gbm_bo *bo)
{
   struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    if(msm_gbm_bo!=NULL)
    {
        return msm_gbm_bo->size;
    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

int msmgbm_validate_device(struct gbm_device *dev){
    struct msmgbm_device*msm_dev = to_msmgbm_device(dev);

    if((msm_dev != NULL) && (msm_dev->magic == QCMAGIC) ) {
        return 1;
    }
    else {
        return 0;
    }
}

int  msmgbm_validate_surface(struct gbm_surface *surf){
    struct msmgbm_surface*msmgbm_surface = to_msmgbm_surface(surf);

    if((msmgbm_surface != NULL) && (msmgbm_surface->magic == QCMAGIC) ) {
        return 1;
    }
    else {
        return 0;
    }
}

static inline void calc_prep_req_timeout(struct drm_msm_timespec *req_timeout, uint32_t msec)
{
    struct timespec time;
    uint32_t second = msec / 1000;
    clock_gettime(CLOCK_MONOTONIC, &time);
    req_timeout->tv_sec = time.tv_sec + second;
    req_timeout->tv_nsec = time.tv_nsec + ((msec - (second * 1000)) * 1000000);
}

int msmgbm_cpu_prep(struct gbm_bo *bo, uint32_t operation)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo( bo);

    if(msm_gbm_bo == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid BO pointer\n",__func__,__LINE__);
        return -1;
    }
    else
    {
        struct drm_msm_gem_cpu_prep cpu_prep_req;
        struct drm_msm_timespec req_timeout;
        int ret  =0;

        if((operation != GBM_BO_PREP_READ) || (operation != GBM_BO_PREP_WRITE) || (operation != GBM_BO_NOSYNC))
        {
            fprintf(stderr,"%s(%d): Invalid operation(%d) pointer\n",__func__,__LINE__,operation);
            return -1;
        }

        memset(&req_timeout, 0, sizeof(req_timeout));
         calc_prep_req_timeout(&req_timeout, 3000);

        memset(&cpu_prep_req, 0, sizeof(cpu_prep_req));
        cpu_prep_req.handle = msm_gbm_bo->base.handle.u32;
        cpu_prep_req.op = operation;
         cpu_prep_req.timeout.tv_sec = req_timeout.tv_sec;
         cpu_prep_req.timeout.tv_nsec = req_timeout.tv_nsec;
        ret = ioctl(msm_gbm_bo->device->fd, DRM_IOCTL_MSM_GEM_CPU_PREP, &cpu_prep_req);
        if (ret)
        {
            fprintf(stderr,"%s(%d):CPU PREP ioctl failed for BO (%x), error = %d\n",__func__,__LINE__,bo,ret);
            return -1;
        }
        return 0;
    }
}

int msmgbm_cpu_fini(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo( bo);

    if(msm_gbm_bo == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid BO pointer\n",__func__,__LINE__);
        return -1;
    }
    else
    {
        struct drm_msm_gem_cpu_fini cpu_fini_req;
        int ret  =0;

        memset(&cpu_fini_req, 0, sizeof(cpu_fini_req));
        cpu_fini_req.handle = msm_gbm_bo->base.handle.u32;
        ret = ioctl(msm_gbm_bo->device->fd, DRM_IOCTL_MSM_GEM_CPU_FINI, &cpu_fini_req);
        if (ret)
        {
            fprintf(stderr,"%s(%d):CPU FINI ioctl Failed for BO (%x), error = %d\n",__func__,__LINE__,bo,ret);
            return -1;
        }
        return 0;
    }
}


const char*  msmgbm_get_drm_device_name(){
    return DRM_DEVICE_NAME;
}

int  msmgbm_device_authenticate_magic(struct gbm_device *dev, uint32_t magic){
    struct msmgbm_device *msm_dev = to_msmgbm_device(dev);

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return -1;
    }
    else
    {
        drm_auth_t auth;
        int ret  =0;
        auth.magic = magic;

        ret = ioctl(msm_dev->fd, DRM_IOCTL_AUTH_MAGIC, &auth);
        if (ret)
        {
            fprintf(stderr,"%s(%d): AUTH_MAGIC failed for device (%x), error = %d\n",__func__,__LINE__,msm_dev,ret);
            return -1;
        }
    }
    return 0;
}


struct gbm_bo*  msmgbm_bo_import_from_name(struct gbm_device *dev, unsigned int name)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device(dev);
    struct drm_gem_open gem_open;
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    int ret =0;

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    memset(&gem_open, 0, sizeof(gem_open));
    gem_open.name = name;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_GEM_OPEN, &gem_open);
    if(ret !=0 ){
        fprintf(stderr,"%s(%d): DRM_IOCTL_GEM_OPEN failed!!!!! error = %d\n",__func__,__LINE__,ret);
        return NULL;
    }

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo =  &msm_gbmbo->base;
    gbmbo ->handle.u32 = gem_open.handle;
    gbmbo->bo_destroy = msmgbm_bo_destroy;
    gbmbo->bo_get_fd= msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write = msmgbm_bo_write;
    msm_gbmbo->device = msm_dev;
    msm_gbmbo->current_state =  GBM_BO_STATE_FREE;
    msm_gbmbo->magic = QCMAGIC;
    msm_gbmbo->name = name;
    msm_gbmbo->size = gem_open.size;

    return gbmbo;
}


int msmgbm_bo_get_name(struct gbm_bo* bo)
{
    struct msmgbm_bo *msm_gbmbo = to_msmgbm_bo(bo);
    struct drm_gem_flink flink;
    int ret;

    if(msm_gbmbo == NULL){
        fprintf(stderr,"%s(%d): INVALID BO pointer\n",__func__,__LINE__);
        return -1;
    }

    if(msm_gbmbo->name == 0)
    {
        memset(&flink, 0, sizeof(flink));
        flink.handle = msm_gbmbo->base.handle.u32;
        ret = ioctl(msm_gbmbo->device->fd, DRM_IOCTL_GEM_FLINK, &flink);
        if(ret)
        {
            fprintf(stderr,"%s(%d): DRM_IOCTL_GEM_FLINK failed!!!!! error = %d\n",__func__,__LINE__,ret);
            return -1;
        }
        msm_gbmbo->name = flink.name;
    }

    return msm_gbmbo->name;
}

