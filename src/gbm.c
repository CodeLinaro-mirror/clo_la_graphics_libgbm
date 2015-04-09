//******************************************************************************************************************************
// Copyright (c) 2014 Qualcomm Technologies, Inc.  All Rights Reserved.
// Qualcomm Technologies Proprietary and Confidential.
//******************************************************************************************************************************

#include <stdio.h>
#include <stdint.h>
#include <gbm.h>
#include  <gbm_priv.h>

int
gbm_device_get_fd(struct gbm_device *gbm_dev)
{
    if(gbm_dev!=NULL){
        return gbm_dev->fd;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return -1;
    }
}

const char *
gbm_device_get_backend_name(struct gbm_device *gbm_dev)
{
    if(gbm_dev!=NULL){
        return gbm_dev->name;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return NULL;
    }
}

int
gbm_device_is_format_supported(struct gbm_device *gbm_dev,
                               unsigned int  format, unsigned int  usage)
{
    if(gbm_dev!=NULL){
        return gbm_dev->is_format_supported(gbm_dev, format,usage);
    }
   else {
      fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
      return -1;
   }
}

void
gbm_device_destroy(struct gbm_device *gbm_dev)
{
    if(gbm_dev!=NULL)
   {
        gbm_dev->refcount--;
        if (gbm_dev->refcount == 0) {
            return gbm_dev->destroy(gbm_dev);
        }
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return ;
    }
}

struct gbm_device *
gbm_create_device(int fd)
{
    struct gbm_backendpriv *backend =NULL;
   struct gbm_device *gbm_dev =NULL;
   backend = msmgbm_get_priv();

   if(backend == NULL) {
       fprintf(stderr,"%s(%d): No backend found, Device creation failed\n",__func__,__LINE__);
      return NULL;
   }

   if(fd <= 0){
       fprintf(stderr,"%s(%d): Inavid file descriptor (%d)\n",__func__,__LINE__,fd);
   }

   gbm_dev = backend->create_device(fd);
   if(gbm_dev == NULL)
   {
       fprintf(stderr,"%s(%d): Device creation failed\n",__func__,__LINE__);
       return NULL;
   }

   gbm_dev->refcount = 1;
   gbm_dev->fd = fd;

   if(backend->backend_name != NULL){
       gbm_dev->name = backend->backend_name;
       fprintf(stderr,"%s(%d): Info: backend name is: %s\n",__func__,__LINE__,gbm_dev->name);
   }
   else
   {
      gbm_dev->name = NULL;
      fprintf(stderr,"%s(%d): Info: backend name is null\n",__func__,__LINE__);
   }

   return gbm_dev;
}

unsigned int
gbm_bo_get_width(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->width;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

unsigned int
gbm_bo_get_height(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->height;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

unsigned int
gbm_bo_get_stride(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->stride;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

unsigned int
gbm_bo_get_format(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->format;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

union gbm_bo_handle
gbm_bo_get_handle(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->handle;
    }
    //else {
        //fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        //return 0;
    //}
}

int
gbm_bo_get_fd(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->bo_get_fd(bo);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

int
gbm_bo_write(struct gbm_bo *bo, const void *buf, size_t count)
{
    if(bo!=NULL){
        return bo->bo_write(bo,buf,count);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

struct gbm_device *
gbm_bo_get_device(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->bo_get_device(bo);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return 0;
    }
}

void
gbm_bo_set_user_data(struct gbm_bo *bo, void *data,
                                void (*destroy_user_data)(struct gbm_bo *, void *))
{
    if(bo!=NULL) {
        bo->user_data = data;
        bo->destroy_user_data = destroy_user_data;
    }
   else {
       fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
   }
   return;
}

void *
gbm_bo_get_user_data(struct gbm_bo *bo)
{
    if(bo!=NULL){
        return bo->user_data;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return NULL;
    }
}

void
gbm_bo_destroy(struct gbm_bo *bo)
{
    if(bo!=NULL){
        if (bo->destroy_user_data) {
            bo->destroy_user_data(bo, bo->user_data);
        }

       bo->bo_destroy(bo);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
    }
    return;
}

struct gbm_bo *
gbm_bo_create(struct gbm_device *gbm_dev,
              uint32_t width, uint32_t height,
              uint32_t format, uint32_t usage)
{
    if (width <= 0 || height <= 0){
        fprintf(stderr,"%s(%d): width(%d) or height(%d) value\n",__func__,__LINE__,width,height);
        return NULL;
    }

    if(gbm_dev!=NULL){
        return gbm_dev->bo_create(gbm_dev,width,height,format,usage);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return NULL;
    }
}

struct gbm_bo *
gbm_bo_import(struct gbm_device *gbm_dev,
              uint32_t type, void *buffer, uint32_t usage)
{
    if(gbm_dev!=NULL){
        return gbm_dev->bo_import(gbm_dev,type,buffer,usage);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return NULL;
    }
}

struct gbm_surface *
gbm_surface_create(struct gbm_device *gbm_dev,
                   uint32_t width, uint32_t height,
                   uint32_t format, uint32_t flags)
{
    if(gbm_dev!=NULL){
        return gbm_dev->surface_create(gbm_dev,width,height,format,flags);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return NULL;
    }
}

void
gbm_surface_destroy(struct gbm_surface *gbm_surf)
{
    if(gbm_surf!=NULL){
        gbm_surf->surface_destroy(gbm_surf);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }
    return;
}

struct gbm_bo *
gbm_surface_lock_front_buffer(struct gbm_surface *gbm_surf)
{
    if(gbm_surf!=NULL){
        return gbm_surf->surface_lock_front_buffer(gbm_surf);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
        return NULL;
    }
}

void
gbm_surface_release_buffer(struct gbm_surface *gbm_surf, struct gbm_bo *bo)
{
    if(gbm_surf != NULL && bo != NULL){
        gbm_surf->surface_release_buffer(gbm_surf, bo);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
    }
    return;
}

int
gbm_surface_has_free_buffers(struct gbm_surface *gbm_surf)
{
    if(gbm_surf != NULL){
        return gbm_surf->surface_has_free_buffers(gbm_surf);
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid surface pointer\n",__func__,__LINE__);
        return 0;
    }
}

