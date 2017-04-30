//**************************************************************************************************
// Copyright (c) 2017 Qualcomm Technologies, Inc.
// All Rights Reserved.
// Confidential and Proprietary - Qualcomm Technologies, Inc.
//**************************************************************************************************

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>
#include <getopt.h>
#include <time.h>
#include <drm/msm_drm.h>
#include <drm/drm.h>
#include <linux/msm_ion.h>
#include <gbm_priv.h>
#include <msmgbm.h>
#ifdef BUILD_HAS_WAYLAND_SUPPORT
#include <wayland-server.h>
#endif




#define DRM_DEVICE_NAME "/dev/dri/card0"
#define DRM_MODULE_NAME "msm_drm"
#define ION_DEVICE_NAME "/dev/ion"
#define YUV_420_SP_BPP  1
#define MAX_YUV_PLANES  3
#define CHROMA_STEP     2
#define msmgbm_perform gbm_perform
#define msmgbm_get_priv gbm_get_priv


#define PAGE_SIZE (4096)
#define ROUND_UP_PAGESIZE(x) (x + (PAGE_SIZE-1)) & ~(PAGE_SIZE-1)


//ION Helper Functions
int ion_open(void)
{
    int fd = open("/dev/ion", O_RDWR);
    if (fd < 0)
        printf("open /dev/ion failed!\n");
    return fd;
}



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

    if(bo!=NULL){
        return bo->ion_fd;
    }
    else {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",
                                            __func__,__LINE__);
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
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",
                                            __func__,__LINE__);
        return NULL;
    }
}

static int
msmgbm_bo_write(struct gbm_bo *bo, const void *buf, size_t count)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
   int mappedNow =0;

    if((msm_gbm_bo!=NULL) && (buf != NULL)){
        if(bo->usage_flags & GBM_BO_USE_WRITE) {

            if(count <=0 || count > msm_gbm_bo->size){
                fprintf(stderr,"%s(%d): Invalid count bytes (%d)\n",
                                            __func__,__LINE__,count);
                return -1;
            }

            if(msm_gbm_bo->cpuaddr == NULL)
            {
                if(msmgbm_bo_cpu_map(bo) == NULL){
                     fprintf(stderr,"%s(%d): Unable to Map to CPU, cannot \
                                            write to BO\n",__func__,__LINE__);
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
        fprintf(stderr,"%s(%d): NULL or Invalid bo or buffer pointer\n",
                                                        __func__,__LINE__);
    }

    return -1;
}


static void
msmgbm_bo_destroy(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    struct ion_handle_data handle_data;
    struct drm_gem_close gem_close;

    int ret = 0;

    if(NULL != msm_gbm_bo){


        GBM_DBG_LOG(stderr,"%s(%d): msm_gbm_bo->cpuaddr=0x%x\n",
                            __func__,__LINE__,msm_gbm_bo->cpuaddr);
        GBM_DBG_LOG(stderr,"%s(%d): msm_gbm_bo->mt_cpuaddr=0x%x\n",
                            __func__,__LINE__,msm_gbm_bo->mt_cpuaddr);

        /*
         * Perform unmap of both the BO buffer and Metadata
         * We are only handling CPU mapping here
         */
        if((msm_gbm_bo->cpuaddr != NULL)||(msm_gbm_bo->mt_cpuaddr != NULL))
            ret = msmgbm_bo_cpu_unmap(bo);
        if(ret)
            fprintf(stderr,"%s(%d): msmgbm_bo_cpu_unmap failed \n",
                                                __func__,__LINE__);

        /*
         * Close the fd's for both BO and Metadata
         */
        if(bo->ion_fd >= 0){
            if(close(bo->ion_fd))
                fprintf(stderr,"%s(%d): Failed to Close bo->ion_fd=%d\n%s\n",
                                        __func__,__LINE__,bo->ion_fd,strerror(errno));
        }

        if(bo->ion_metadata_fd >= 0){
            if(close(bo->ion_metadata_fd))
                fprintf(stderr,"%s(%d): Failed to Close bo->ion_metadata_fd=%d\n %s\n",
                                __func__,__LINE__,bo->ion_metadata_fd,strerror(errno));
        }

        /*
         * Close the GEM handle for both the BO buffer and Metadata
         */
        memset(&gem_close, 0, sizeof(gem_close));
        if(bo->handle.u32){
            gem_close.handle=bo->handle.u32;
            if(ioctl(msm_gbm_bo->device->fd,DRM_IOCTL_GEM_CLOSE,&gem_close))
                fprintf(stderr,"%s(%d): Failed to Close GEM Handle for BO=%p\n%s\n",
                                    __func__,__LINE__,bo->handle.u32,strerror(errno));
        }

        memset(&gem_close, 0, sizeof(gem_close));
        if(bo->metadata_handle.u32){
            gem_close.handle=bo->metadata_handle.u32;
            if(ioctl(msm_gbm_bo->device->fd,DRM_IOCTL_GEM_CLOSE,&gem_close))
                fprintf(stderr,"%s(%d): Failed to Close GEM Handle for BO=%p\n%s\n",
                            __func__,__LINE__,bo->metadata_handle.u32,strerror(errno));

        }

        memset(&handle_data, 0, sizeof(handle_data));
        handle_data.handle=msm_gbm_bo->ion_handle;

        //Free ION Memory
        if(msm_gbm_bo->ion_handle > 0) {
            //Free the ION Handle since we have the fd to deal with
            if(ioctl(msm_gbm_bo->device->iondev_fd, ION_IOC_FREE, &handle_data)){
                fprintf(stderr,"%s(%d): Failed to do ION_IOC_FREE  on BO Err:\n %s\n",
                                                    __func__,__LINE__,strerror(errno));
            }
        }

        memset(&handle_data, 0, sizeof(handle_data));
        handle_data.handle=msm_gbm_bo->ion_mt_handle;

        if(msm_gbm_bo->ion_mt_handle > 0) {
            //Free the ION Handle since we have the fd to deal with
            if(ioctl(msm_gbm_bo->device->iondev_fd, ION_IOC_FREE, &handle_data)){
                fprintf(stderr,"%s(%d): Failed to do ION_IOC_FREE  on BO Err:\n %s\n",
                                                    __func__,__LINE__,strerror(errno));
            }
        }

        /*
         * Free the msm_gbo object
         */
        if(msm_gbm_bo != NULL){
            GBM_DBG_LOG(stderr,"%s(%d):msm_gbm_bo handle to be freed for BO=%p\n",
                                                    __func__,__LINE__,msm_gbm_bo);
            free(msm_gbm_bo);
            msm_gbm_bo = NULL;
        }
    }
    else
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);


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
        case GBM_FORMAT_YCbCr_420_SP:
        case GBM_FORMAT_YCrCb_420_SP:
        case GBM_FORMAT_YCbCr_420_SP_VENUS:
        case GBM_FORMAT_NV12_ENCODEABLE:
        case GBM_FORMAT_NV12:
             GBM_DBG_LOG(stderr,"%s(%d):YUV format BPP\n",__func__,__LINE__);
            return 1;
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
        case GBM_FORMAT_YCbCr_420_SP:
        case GBM_FORMAT_YCrCb_420_SP:
        case GBM_FORMAT_YCbCr_420_SP_VENUS:
        case GBM_FORMAT_NV12_ENCODEABLE:
        case GBM_FORMAT_NV12:
            is_supported = 1;
            GBM_DBG_LOG(stderr,"%s(%d):Valid format\n",__func__,__LINE__);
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


static struct gbm_bo *
msmgbm_bo_create(struct gbm_device *gbm,
              uint32_t width, uint32_t height,
              uint32_t format, uint32_t usage)
{
    int ret = 0;
    int drm_fd = -1;    // Master fd for DRM
    void *base = NULL;
    void *mt_base = NULL;
    uint32_t aligned_width;
    uint32_t aligned_height;
    uint32_t bo_handles[4] = {0};
    uint32_t pitches[4] = {0};
    uint32_t offsets[4] = {0};
    uint32_t flags = 0;
    uint32_t Bpp = 0;
    uint32_t size = 0;
    uint32_t mt_size = 0;
    uint32_t gem_handle = 0;
    uint32_t mt_gem_handle = 0;
    struct msmgbm_device *msm_dev = to_msmgbm_device(gbm);
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    struct ion_handle_data handle_data;
    struct ion_fd_data fd_data;
    struct ion_handle_data mt_handle_data;
    struct ion_fd_data mt_fd_data;
    struct ion_allocation_data ionAllocData;
    struct drm_prime_handle drm_args;
    struct gbm_bufdesc bufdesc={width,height,format,usage};


    /*Currently by default we query the aligned dimensions from
      adreno utils*/
    qry_aligned_wdth_hght(&bufdesc, &aligned_width,&aligned_height);

    size=qry_size(&bufdesc,aligned_width,aligned_height);

    GBM_DBG_LOG(stderr,"%s(%d):\n size=%d\n width=%d\n height=%d\n aligned_width=%d\n"
                          " aligned_height=%d\n",__func__,__LINE__,size,width,height,
                                                       aligned_width,aligned_height);


    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(width  <= 0 || height <=0){
        fprintf(stderr,"%s(%d): INVALID width or height\n",__func__,__LINE__);
        return NULL;
    }

    if(1 == IsFormatSupported(format))
        Bpp = GetFormatBpp(format);
    else
    {
        fprintf(stderr,"%s(%d): Format (0x%x) not supported\n",
                                                __func__,__LINE__,format);
        return NULL;
    }

    /* First we will get ion_fd and gem handle for the frame buffer
     * Size of the ION buffer is in accordance to returned from the adreno helpers
     * Alignment of the buffer is fixed to Page size
     * ION Memory is from, the System heap
     * We get the gem handle from the ion fd using PRIME ioctls
     */

    memset(&ionAllocData, 0, sizeof(ionAllocData));
    memset(&fd_data, 0, sizeof(fd_data));
    memset(&handle_data, 0, sizeof(handle_data));

    /*
     * Depending on the usage flag settinggs we check for the heap from which the ION buffer
     * has to be allocated from.
     * Also cache/non cache buffer allocation
     */

    if(usage & GBM_BO_USAGE_PROTECTED_QTI) {
        ionAllocData.heap_id_mask= ION_HEAP(ION_SECURE_HEAP_ID); /* Secure Heap */
        ionAllocData.flags= ION_FLAG_SECURE;

    }else
        ionAllocData.heap_id_mask= ION_HEAP(ION_SYSTEM_HEAP_ID); /* System Heap */


    //Check for Uncached buffer req
    //ionAllocData.flags|= (usage & GBM_BO_USAGE_UNCACHED_QCOM)?0:ION_FLAG_CACHED;
    ionAllocData.flags=0;
    ionAllocData.len = size;
    ionAllocData.align = 4096; /*Page size */


    //This ioctl should have failed for a wrong fd, but it does not returns 0
    if(!(ioctl(msm_dev->iondev_fd, ION_IOC_ALLOC, &ionAllocData))){

        fd_data.handle = ionAllocData.handle;
        handle_data.handle = ionAllocData.handle;
        GBM_DBG_LOG(stderr,"%s(%d): fd_data.handle:= %p\n",
                            __func__,__LINE__,fd_data.handle);
        GBM_DBG_LOG(stderr,"%s(%d): ionAllocData.handle:= %p\n",
                            __func__,__LINE__,ionAllocData.handle);



        if(!(ioctl(msm_dev->iondev_fd, ION_IOC_MAP, &fd_data))){

            GBM_DBG_LOG(stderr,"%s(%d): fd_data.fd:= %d\n",
                                    __func__,__LINE__,fd_data.fd);

            //Do not mmap if it is secure operation.
            if(!(ionAllocData.flags & ION_FLAG_SECURE)) {



                base = mmap(NULL,size, PROT_READ|PROT_WRITE, MAP_SHARED,
                        fd_data.fd, 0);
                if(base == MAP_FAILED) {
                    fprintf(stderr,"%s(%d): mmap failed memory on BO Err:\n %s\n",
                                               __func__,__LINE__,strerror(errno));
                    ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &handle_data);
                    return NULL;
                }

                GBM_DBG_LOG(stderr,"%s(%d): BO Mapped Addr:= %p\n",
                                                __func__,__LINE__,base);

            }
        }else{

            fprintf(stderr,"%s(%d): ION_IOC_MAP failed on  BO Err:\n %s\n",
                                        __func__,__LINE__,strerror(errno));
            ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &handle_data);
            return NULL;
        }

    }else{

        fprintf(stderr,"%s(%d): Failed ION_IOC_ALLOC  on BO Err:\n %s\n",
                                        __func__,__LINE__,strerror(errno));
        return NULL;
    }

    //Use PRIME ioctl to convert to GEM handle
    memset(&drm_args, 0, sizeof(drm_args));
    if(msm_dev->fd > 0)
    {

        if(fd_data.fd >0)
        {
            //Perform DRM IOCTL FD to Handle
            drm_args.fd = fd_data.fd;
            if(ioctl(msm_dev->fd,DRM_IOCTL_PRIME_FD_TO_HANDLE, &drm_args))
            {
                fprintf(stderr,"%s(%d): DRM_IOCTL_PRIME_FD_TO_HANDLE failed =%d\n %s\n",
                                            __func__,__LINE__,fd_data.fd,strerror(errno));
                return NULL;
            }
        }
        else
        {
            fprintf(stderr,"%s(%d): ION_IOC_MAP failed on BO Err:\n %s\n",
                                        __func__,__LINE__,strerror(errno));
            return NULL;
        }

    }else
    {
        fprintf(stderr,"%s(%d): DRM open failed error = %d\n %s\n",
                                __func__,__LINE__,strerror(errno));
        return NULL;
    }

    gem_handle=drm_args.handle;
    GBM_DBG_LOG(stderr,"%s(%d): Gem Handle for BO =:%p\n",
                            __func__,__LINE__,gem_handle);

#if 0

    //Free the ION Handle since we have the fd to deal with
    if(ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &handle_data)){
        fprintf(stderr,"%s(%d): Failed to do ION_IOC_FREE  on BO Err:\n %s\n",
                                            __func__,__LINE__,strerror(errno));
        return NULL;
    }
#endif


    /* To get ion_fd and gem handle for the metadata structure
     * Alignment of the buffer is fixed to Page size
     * ION Memory is from, the System heap
     * We get the gem handle from the ion fd using PRIME ioctls
     */

   //Reset the data objects to be used for ION IOCTL's
    memset(&ionAllocData, 0, sizeof(ionAllocData));
    memset(&mt_fd_data, 0, sizeof(mt_fd_data));
    memset(&handle_data, 0, sizeof(handle_data));

    ionAllocData.len = sizeof(struct meta_data_t);
    ionAllocData.align = 4096; /*Page size */
    ionAllocData.heap_id_mask= ION_HEAP(ION_SYSTEM_HEAP_ID); /* System Heap */
    ionAllocData.flags |= ION_FLAG_CACHED;

    mt_size=ionAllocData.len;

    if((ioctl(msm_dev->iondev_fd, ION_IOC_ALLOC, &ionAllocData)) == 0){

        mt_fd_data.handle = ionAllocData.handle;
        mt_handle_data.handle = ionAllocData.handle;


        if((ioctl(msm_dev->iondev_fd, ION_IOC_MAP, &mt_fd_data)) == 0){

            GBM_DBG_LOG(stderr,"%s(%d): mt_fd_data.fd:= %d\n",
                                __func__,__LINE__,mt_fd_data.fd);


            mt_base = mmap(NULL, mt_size, PROT_READ|PROT_WRITE, MAP_SHARED, mt_fd_data.fd, 0);
            if(mt_base == MAP_FAILED) {
                fprintf(stderr,"%s(%d): Failed to do  mapping on Metadata BO Err:\n %s\n",
                                                        __func__,__LINE__,strerror(errno));
                ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &mt_handle_data);
                return NULL;
            }
            GBM_DBG_LOG(stderr,"%s(%d): MT_BO Mapped Addr:= %p\n",
                                            __func__,__LINE__,mt_base);

        }else
        {
            fprintf(stderr,"%s(%d): ION_IOC_MAP failed on Metadata BO Err:\n %s\n",
                                                __func__,__LINE__,strerror(errno));
            ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &mt_handle_data);
            return NULL;
        }

    }else
    {
        fprintf(stderr,"%s(%d): Failed ION_IOC_ALLOC on Metadata BO Err:\n %s\n",
                                                __func__,__LINE__,strerror(errno));
        return NULL;
    }


    //Use PRIME ioctl to convert to GEM handle
    memset(&drm_args, 0, sizeof(drm_args));
    //Use drm fd returned from previous drmOpen API
    if(mt_fd_data.fd >0)
    {
        //Perform DRM IOCTL FD to Handle
        drm_args.fd = mt_fd_data.fd;
        if(ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &drm_args))
        {
            fprintf(stderr,"%s(%d): failed to import gem_handle for Metadata from prime_fd=%d\n %s\n",
                                                        __func__,__LINE__,mt_fd_data.fd,strerror(errno));
            //close(drm_fd);
            return NULL;
        }
    }
    else
    {
        fprintf(stderr,"%s(%d): ION_IOC_MAP failed for Metadata Err: \n %s\n",
                                            __func__,__LINE__,strerror(errno));
        return NULL;
    }

    mt_gem_handle=drm_args.handle;
    fprintf(stderr,"%s(%d): Gem Handle for Metadata =:%p\n",__func__,__LINE__,mt_gem_handle);


#if 0

    //Free the ION Handle since we have the fd to deal with
    if(ioctl(msm_dev->iondev_fd, ION_IOC_FREE, &mt_handle_data)){
        fprintf(stderr,"%s(%d): Failed to do ION_IOC_FREE  on Metadata BO Err:\n %s\n",
                                                        __func__,__LINE__,strerror(errno));
        return NULL;
    }

#endif


    /*
     * Initialize the gbm bo object with the handle's and fd's
     */
    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo = &msm_gbmbo->base;
    gbmbo->ion_fd = fd_data.fd;
    gbmbo->handle.u32 = gem_handle;
    gbmbo->ion_metadata_fd = mt_fd_data.fd;
    gbmbo->metadata_handle.u32 = mt_gem_handle;
    gbmbo->fbid =0;                                     //$ drmModeAddFB2 ?
    gbmbo->format = format;
    gbmbo->width = width;                               //BO width
    gbmbo->height= height;                              //BO height
    gbmbo->stride= aligned_width*Bpp;
    gbmbo->size = size;                                 // Calculated by qry_size
    gbmbo->usage_flags=usage;
    gbmbo->bo_destroy = msmgbm_bo_destroy;
    gbmbo->bo_get_fd = msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write = msmgbm_bo_write;
    msm_gbmbo->device = msm_dev;
    msm_gbmbo->cpuaddr=base;
    msm_gbmbo->mt_cpuaddr=mt_base;
    msm_gbmbo->current_state =  GBM_BO_STATE_FREE;
    msm_gbmbo->size = size;
    msm_gbmbo->mt_size=mt_size;
    msm_gbmbo->magic = QCMAGIC;
    msm_gbmbo->ion_handle=handle_data.handle;
    msm_gbmbo->ion_mt_handle=mt_handle_data.handle;

    bo_handles[0] = gbmbo->handle.u32;
    pitches[0] = gbmbo->stride;
    return gbmbo;
}


//$As a part of import do we need to support metadata imports as well?
struct gbm_bo *
msmgbm_bo_import_fd(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    struct drm_prime_handle gemimport_req;
    struct drm_prime_handle mtdadta_gemimport_req;
    struct gbm_import_fd_data *buffer_info = (struct gbm_import_fd_data *)buffer;
    struct gbm_device* gbm_dev = &(msm_dev->base);
    struct gbm_bufdesc bufdesc;
    int ret = 0;
    int Bpp=0;
    unsigned int size=0;
    unsigned int aligned_width;
    unsigned int aligned_height;

    if (buffer_info == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer_info\n",__func__,__LINE__);
        return NULL;
    }

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(buffer_info->fd < 0)
    {
        fprintf(stderr,"%s(%d): INVALID File descriptor(%d)\n",__func__,__LINE__, buffer_info->fd);
        return NULL;
    }

    int dup_fd = dup(buffer_info->fd);
    fprintf(stderr,"%s(%d): fd: %d dup_fd: %d \n",__func__,__LINE__, buffer_info->fd, dup_fd);
    fprintf(stderr,"%s(%d): format: 0x%x width: %d height: %d \n",__func__,__LINE__, buffer_info->format, buffer_info->width, buffer_info->height);
    if(1 == IsFormatSupported(buffer_info->format))
        Bpp = GetFormatBpp(buffer_info->format);
    else
    {
        fprintf(stderr,"%s(%d): Format (0x%x) not supported\n",
                                            __func__,__LINE__,buffer_info->format);
        return NULL;
    }

    /* Import the gem handle for image BO */
    memset(&gemimport_req, 0, sizeof(gemimport_req));
    gemimport_req.fd = dup_fd;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &gemimport_req);

    if (ret != 0){
        fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                            __func__,__LINE__,msm_dev,ret);
        return NULL;
    }

    memset(&mtdadta_gemimport_req, 0, sizeof(mtdadta_gemimport_req));

    //Initialize the helper structure
    bufdesc.Width=buffer_info->width;
    bufdesc.Height=buffer_info->height;
    bufdesc.Format=buffer_info->format;
    bufdesc.Usage=usage;

    /*Query the size*/
    /*Currently by default we query the aligned dimensions from
      adreno utils*/
    qry_aligned_wdth_hght(&bufdesc, &aligned_width,&aligned_height);
    size=qry_size(&bufdesc,aligned_width,aligned_height);

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo                = &msm_gbmbo->base;
    gbmbo->ion_fd        = dup_fd;
    gbmbo->ion_metadata_fd = -1;
    gbmbo->handle.u32    = gemimport_req.handle;
    gbmbo->usage_flags   = usage;
    gbmbo->format        = buffer_info->format;
    gbmbo->width         = buffer_info->width;
    gbmbo->height        = buffer_info->height;
    gbmbo->stride        = Bpp*aligned_width;
    gbmbo->size          = size;
    gbmbo->bo_destroy    = msmgbm_bo_destroy;
    gbmbo->bo_get_fd     = msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write      = msmgbm_bo_write;
    msm_gbmbo->device    = msm_dev;
    msm_gbmbo->current_state   =  GBM_BO_STATE_FREE;
    gbmbo->metadata_handle.u32 = NULL;
    msm_gbmbo->size      = size;
    msm_gbmbo->magic     = QCMAGIC;

    return gbmbo;

}

struct gbm_bo *
msmgbm_bo_import_wl_buffer(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    struct drm_prime_handle gemimport_req;
    struct drm_prime_handle mtdadta_gemimport_req;
    struct wl_resource* resource = NULL;
    struct gbm_buf_info *buffer_info = NULL;
    struct gbm_device* gbm_dev = &(msm_dev->base);
    struct gbm_bufdesc bufdesc;
    int ret = 0;
    int Bpp=0;
    unsigned int size=0;
    unsigned int aligned_width;
    unsigned int aligned_height;


    resource = (struct wl_resource*)(buffer);
    if (resource == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer_info\n",__func__,__LINE__);
        return NULL;
    }

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    buffer_info = wl_resource_get_user_data(resource);
    if (buffer_info == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer\n",__func__,__LINE__);
        return NULL;
    }

    if(buffer_info->fd < 0)
    {
        fprintf(stderr,"%s(%d): INVALID File descriptor(%d)\n",__func__,__LINE__, buffer_info->fd);
        return NULL;
    }

    int dup_fd = dup(buffer_info->fd);
    fprintf(stderr,"%s(%d): fd: %d dup_fd: %d metadata_fd: %d \n",__func__,__LINE__, buffer_info->fd, dup_fd, buffer_info->metadata_fd);
    fprintf(stderr,"%s(%d): format: 0x%x width: %d height: %d \n",__func__,__LINE__, buffer_info->format, buffer_info->width, buffer_info->height);
    if(1 == IsFormatSupported(buffer_info->format))
        Bpp = GetFormatBpp(buffer_info->format);
    else
    {
        fprintf(stderr,"%s(%d): Format (0x%x) not supported\n",
                                                __func__,__LINE__,buffer_info->format);
        return NULL;
    }

    /* Import the gem handle for image BO */
    memset(&gemimport_req, 0, sizeof(gemimport_req));
    gemimport_req.fd = dup_fd;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &gemimport_req);

    if (ret != 0){
        fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                            __func__,__LINE__,msm_dev,ret);
        return NULL;
    }

    memset(&mtdadta_gemimport_req, 0, sizeof(mtdadta_gemimport_req));

    if(buffer_info->metadata_fd < 0)
        fprintf(stderr,"%s(%d): INVALID Metadata File descriptor provided(%d)\n",__func__,__LINE__, buffer_info->metadata_fd);
    else
    {

        /* Import the gem handle for metadata BO */
        mtdadta_gemimport_req.fd = buffer_info->metadata_fd;

        ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &mtdadta_gemimport_req);

        if (ret != 0){
            fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                                __func__,__LINE__,msm_dev,ret);
            return NULL;
        }
    }

    //Initialize the helper structure
    bufdesc.Width=buffer_info->width;
    bufdesc.Height=buffer_info->height;
    bufdesc.Format=buffer_info->format;
    bufdesc.Usage=usage;

    /*Query the size*/
    /*Currently by default we query the aligned dimensions from
      adreno utils*/
    qry_aligned_wdth_hght(&bufdesc, &aligned_width,&aligned_height);
    size=qry_size(&bufdesc,aligned_width,aligned_height);

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo                = &msm_gbmbo->base;
    gbmbo->ion_fd        = dup_fd;
    gbmbo->ion_metadata_fd = buffer_info->metadata_fd;
    gbmbo->handle.u32    = gemimport_req.handle;
    gbmbo->usage_flags   = usage;
    gbmbo->format        = buffer_info->format;
    gbmbo->width         = buffer_info->width;
    gbmbo->height        = buffer_info->height;
    gbmbo->stride        = Bpp*aligned_width;
    gbmbo->size          = size;
    gbmbo->bo_destroy    = msmgbm_bo_destroy;
    gbmbo->bo_get_fd     = msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write      = msmgbm_bo_write;
    msm_gbmbo->device    = msm_dev;
    msm_gbmbo->current_state   =  GBM_BO_STATE_FREE;
    gbmbo->metadata_handle.u32 = mtdadta_gemimport_req.handle;
    msm_gbmbo->size      = size;
    msm_gbmbo->magic     = QCMAGIC;

    return gbmbo;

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
msmgbm_bo_import_gbm_buf(struct msmgbm_device *msm_dev,
                                                      void *buffer, uint32_t usage)
{
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    struct drm_prime_handle gemimport_req;
    struct drm_prime_handle mtdadta_gemimport_req;
    struct gbm_buf_info *buffer_info = NULL;
    struct gbm_device* gbm_dev = &(msm_dev->base);
    struct gbm_bufdesc bufdesc;
    int ret = 0;
    int Bpp=0;
    unsigned int size=0;
    unsigned int aligned_width;
    unsigned int aligned_height;


    buffer_info = (struct gbm_buf_info*)(buffer);
    if (buffer_info == NULL){
        fprintf(stderr, "%s(%d): INVALID buffer_info\n",__func__,__LINE__);
        return NULL;
    }

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(buffer_info->fd < 0)
    {
        fprintf(stderr,"%s(%d): INVALID File descriptor(%d)\n",__func__,__LINE__, buffer_info->fd);
        return NULL;
    }

    int dup_fd = dup(buffer_info->fd);
    fprintf(stderr,"%s(%d): fd: %d dup_fd: %d metadata_fd: %d \n",__func__,__LINE__, buffer_info->fd, dup_fd, buffer_info->metadata_fd);
    fprintf(stderr,"%s(%d): format: 0x%x width: %d height: %d \n",__func__,__LINE__, buffer_info->format, buffer_info->width, buffer_info->height);
    if(1 == IsFormatSupported(buffer_info->format))
        Bpp = GetFormatBpp(buffer_info->format);
    else
    {
        fprintf(stderr,"%s(%d): Format (0x%x) not supported\n",
                                                    __func__,__LINE__,buffer_info->format);
        return NULL;
    }

    /* Import the gem handle for image BO */
    memset(&gemimport_req, 0, sizeof(gemimport_req));
    gemimport_req.fd = dup_fd;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &gemimport_req);

    if (ret != 0){
        fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                            __func__,__LINE__,msm_dev,ret);
        return NULL;
    }

    memset(&mtdadta_gemimport_req, 0, sizeof(mtdadta_gemimport_req));

    if(buffer_info->metadata_fd < 0)
        fprintf(stderr,"%s(%d): INVALID Metadata File descriptor provided(%d)\n",__func__,__LINE__, buffer_info->metadata_fd);
    else
    {

        /* Import the gem handle for metadata BO */
        mtdadta_gemimport_req.fd = buffer_info->metadata_fd;

        ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &mtdadta_gemimport_req);

        if (ret != 0){
            fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                                __func__,__LINE__,msm_dev,ret);
            return NULL;
        }
    }

    //Initialize the helper structure
    bufdesc.Width=buffer_info->width;
    bufdesc.Height=buffer_info->height;
    bufdesc.Format=buffer_info->format;
    bufdesc.Usage=usage;

    /*Query the size*/
    /*Currently by default we query the aligned dimensions from
      adreno utils*/
    qry_aligned_wdth_hght(&bufdesc, &aligned_width,&aligned_height);
    size=qry_size(&bufdesc,aligned_width,aligned_height);

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo                  = &msm_gbmbo->base;
    gbmbo->ion_fd          = dup_fd;
    gbmbo->ion_metadata_fd = buffer_info->metadata_fd;
    gbmbo->handle.u32      = gemimport_req.handle;
    gbmbo->usage_flags     = usage;
    gbmbo->format          = buffer_info->format;
    gbmbo->width           = buffer_info->width;
    gbmbo->height          = buffer_info->height;
    gbmbo->stride          = Bpp*aligned_width;
    gbmbo->size            = size;
    gbmbo->bo_destroy      = msmgbm_bo_destroy;
    gbmbo->bo_get_fd       = msmgbm_bo_get_fd;
    gbmbo->bo_get_device   = msmgbm_bo_get_device;
    gbmbo->bo_write        = msmgbm_bo_write;
    msm_gbmbo->device      = msm_dev;
    msm_gbmbo->current_state   =  GBM_BO_STATE_FREE;
    gbmbo->metadata_handle.u32 = NULL;
    msm_gbmbo->size            = size;
    msm_gbmbo->magic           = QCMAGIC;

    return gbmbo;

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

    fprintf(stderr,"%s(%d):msmgbm_bo_import invoked\n",__func__,__LINE__);

     switch(type){
     case GBM_BO_IMPORT_FD:
         fprintf(stderr,"%s(%d):msmgbm_bo_import_fd invoked\n",__func__,__LINE__);
         return msmgbm_bo_import_fd(msm_dev,buffer,usage);
         break;
     case GBM_BO_IMPORT_WL_BUFFER:
         fprintf(stderr,"%s(%d):msmgbm_bo_import_wl_buffer invoked\n",__func__,__LINE__);
         return msmgbm_bo_import_wl_buffer(msm_dev,buffer,  usage);
         break;
     case GBM_BO_IMPORT_EGL_IMAGE:
        fprintf(stderr,"%s(%d):msmgbm_bo_import_image invoked\n",__func__,__LINE__);
        return msmgbm_bo_import_egl_image(msm_dev,buffer, usage);
        break;
     case GBM_BO_IMPORT_GBM_BUF_TYPE:
        fprintf(stderr,"%s(%d):msmgbm_bo_import_gbm_buf invoked\n",__func__,__LINE__);
        return msmgbm_bo_import_gbm_buf(msm_dev,buffer, usage);
        break;
     default:
         fprintf(stderr,"%s(%d): Invalid buffer type (%d), error = %d\n",
                                                    __func__,__LINE__,type);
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
            if((msm_gbm_surface->bo[index]!= NULL) && \
                (msm_gbm_surface->bo[index]->current_state == GBM_BO_STATE_NEW_FRONT_BUFFER))
            {
                msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_INUSE_BY_COMPOSITOR;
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

    //Destroy the platform wrapper cpp object
    platform_wrap_deinstnce();


    //Close the ion device fd
    if(msm_dev->iondev_fd > 0)
        close(msm_dev->iondev_fd);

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

   //Instantiate the platform wrapper cpp object
   if(platform_wrap_instnce())
     return NULL;


    //open the ion device
    msm_gbmdevice->iondev_fd=ion_open();
    if (msm_gbmdevice->iondev_fd < 0){

        fprintf(stderr,"%s(%d): Failed to open ION device\n",__func__,__LINE__);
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

struct gbm_backendpriv *msmgbm_get_priv(void)
{
    return &msm_priv;
}

//$this API Vs QCMAGIC
unsigned int msmgbm_device_get_magic(struct gbm_device *dev)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device( dev);

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return 0;
    }
    else
    {
        drm_auth_t auth;
        int ret  =0;
        memset(&auth, 0, sizeof(drm_auth_t));

        ret = ioctl(msm_dev->fd, DRM_IOCTL_GET_MAGIC, &auth);
        if (ret)
        {
            fprintf(stderr,"%s(%d): GET_MAGIC failed for device (%x)\n %s\n",
                                    __func__,__LINE__,msm_dev,strerror(errno));
            return 0;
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
                     return GBM_ERROR_NONE;
            }
        }
        fprintf(stderr,"%s(%d): INVALID BO, Passed BO was not obtained using \
                                msmgbm_surface_get_free_bo\n",__func__,__LINE__);
        return GBM_ERROR_NO_RESOURCES;
#else
        for(index =0; index < NUM_BACK_BUFFERS; index++)
        {
            if(msm_gbm_surface->bo_slot[index] == SURFACE_BOSLOT_STATE_FREE)
            {
                msm_gbm_surface->bo_slot[index] = SURFACE_BOSLOT_STATE_HAS_NEW_FRONT_BUFFER;
                msm_gbm_surface->bo[index] = msm_gbm_bo;
                msm_gbm_surface->bo[index]->current_state = GBM_BO_STATE_NEW_FRONT_BUFFER;
                return GBM_ERROR_NONE;
            }
        }
        fprintf(stderr,"%s(%d): NO Free BO slot found!!\n",__func__,__LINE__);
       return GBM_ERROR_NO_RESOURCES;
#endif
    }
    else
    {
         fprintf(stderr,"%s(%d): INVALID BO or Surface pointer\n",__func__,__LINE__);
         return GBM_ERROR_BAD_HANDLE;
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

       msm_gbm_bo->cpuaddr = mmap(0, bo->size, PROT_READ | PROT_WRITE, MAP_SHARED,
                                  bo->ion_fd, 0);

        if(msm_gbm_bo->cpuaddr == ((void *)-1))
        {
              msm_gbm_bo->cpuaddr = NULL;
              fprintf(stderr,"%s(%d): CPU MAP FAILED for BO(%x)\n",__func__,__LINE__,bo);
        }

    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        msm_gbm_bo->cpuaddr = NULL;
    }

    return msm_gbm_bo->cpuaddr;
}

int msmgbm_bo_cpu_unmap(struct gbm_bo *bo)
{
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    if(msm_gbm_bo!=NULL)
    {
        //BO buffer
        if (msm_gbm_bo->cpuaddr != NULL)
        {

            GBM_DBG_LOG(stderr,"%s(%d): unmapping msm_gbm_bo->cpuaddr=0x%x\n",
                                           __func__,__LINE__,msm_gbm_bo->cpuaddr);
            if(munmap((void *)msm_gbm_bo->cpuaddr, bo->size))
                fprintf(stderr,"%s(%d): munmap failed for msm_gbm_bo->cpuaddr=0x%x\n",
                                                __func__,__LINE__,msm_gbm_bo->cpuaddr);
        }
        msm_gbm_bo->cpuaddr = NULL;

        //Metadata buffer
        if (msm_gbm_bo->mt_cpuaddr != NULL)
        {
            GBM_DBG_LOG(stderr,"%s(%d): unmapping msm_gbm_bo->mt_cpuaddr=0x%x\n",
                                           __func__,__LINE__,msm_gbm_bo->mt_cpuaddr);
            if(munmap((void *)msm_gbm_bo->mt_cpuaddr, msm_gbm_bo->mt_size))
                fprintf(stderr,"%s(%d): munmap failed for msm_gbm_bo->mt_cpuaddr=0x%x\n",
                                                __func__,__LINE__,msm_gbm_bo->mt_cpuaddr);
        }
        msm_gbm_bo->mt_cpuaddr = NULL;

        return GBM_ERROR_NONE;
    }
    else
    {
        fprintf(stderr,"%s(%d): NULL or Invalid bo pointer\n",__func__,__LINE__);
        return GBM_ERROR_BAD_HANDLE;
    }
}





//$ how to go about the same
void* msmgbm_bo_gpu_map(struct gbm_bo *bo)
{
    /* John --  This piece of the code needs to go through UHAB to get GPU address */
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(bo);
    return GBM_ERROR_UNSUPPORTED;
}

int msmgbm_bo_gpu_unmap(struct gbm_bo *bo)
{
    // BO will be unmapped from GPU MMU after GEM CLOSE. Silent return
    return GBM_ERROR_UNSUPPORTED;
}

static inline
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
        return GBM_ERROR_BAD_HANDLE;
    }
}

static inline
int msmgbm_validate_device(struct gbm_device *dev){
    struct msmgbm_device*msm_dev = to_msmgbm_device(dev);

    if((msm_dev != NULL) && (msm_dev->magic == QCMAGIC) ) {
        return GBM_ERROR_NONE;
    }
    else {
        return GBM_ERROR_BAD_HANDLE;
    }
}

static inline
int  msmgbm_validate_surface(struct gbm_surface *surf){
    struct msmgbm_surface*msmgbm_surface = to_msmgbm_surface(surf);

    if((msmgbm_surface != NULL) && (msmgbm_surface->magic == QCMAGIC) ) {
        return GBM_ERROR_NONE;
    }
    else {
        return GBM_ERROR_BAD_HANDLE;
    }
}

#if 0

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
    /* John -- This function is not used */
    return 0;
}

int msmgbm_cpu_fini(struct gbm_bo *bo)
{
    /* John -- This function is not used */
    return 0;
}

#endif

static inline
const char*  msmgbm_get_drm_device_name(void){
    return DRM_DEVICE_NAME;
}

int  msmgbm_device_authenticate_magic(struct gbm_device *dev, drm_magic_t magic){
    struct msmgbm_device *msm_dev = to_msmgbm_device(dev);

    if(msm_dev == NULL){
        fprintf(stderr,"%s(%d): NULL or Invalid device pointer\n",__func__,__LINE__);
        return GBM_ERROR_BAD_HANDLE;
    }
    else
    {
        drm_auth_t auth;
        int ret  =0;
        memset(&auth, 0, sizeof(drm_auth_t));
        auth.magic = magic;

        ret = ioctl(msm_dev->fd, DRM_IOCTL_AUTH_MAGIC, &auth);
        if (ret)
        {
            fprintf(stderr,"%s(%d): AUTH_MAGIC failed for device (%x)\n %s\n",
                                    __func__,__LINE__,msm_dev,strerror(errno));
            return GBM_ERROR_BAD_VALUE;
        }
    }
    return GBM_ERROR_NONE;

}


struct gbm_bo*  msmgbm_bo_import_from_name(struct gbm_device *dev, unsigned int name)
{
    struct msmgbm_device *msm_dev = to_msmgbm_device(dev);
    struct drm_prime_handle gemimport_req;
    struct gbm_bo *gbmbo = NULL;
    struct msmgbm_bo *msm_gbmbo = NULL;
    int fd = (int)name;
    int ret=0;


    if(NULL == msm_dev){
        fprintf(stderr,"%s(%d): INVALID Device pointer\n",__func__,__LINE__);
        return NULL;
    }

    if(0 > fd)
    {
        fprintf(stderr,"%s(%d): INVALID File descriptor(%d)\n",__func__,__LINE__, name);
        return NULL;
    }

    memset(&gemimport_req, 0, sizeof(gemimport_req));
    gemimport_req.fd = fd;

    ret = ioctl(msm_dev->fd, DRM_IOCTL_PRIME_FD_TO_HANDLE, &gemimport_req);

    if (ret != 0){
        fprintf(stderr,"%s(%d): PRIME FD to Handle failed on device(%x), error = %d\n",
                                                        __func__,__LINE__,msm_dev,ret);
        return NULL;
    }

    msm_gbmbo = (struct msmgbm_bo *)calloc(1, sizeof(struct msmgbm_bo));

    if (msm_gbmbo == NULL) {
        fprintf(stderr,"%s(%d): Unable to allocate BO OoM\n",__func__,__LINE__);
        return NULL;
    }

    gbmbo =  &msm_gbmbo->base;
    gbmbo->ion_fd = fd;
    gbmbo->handle.u32 = gemimport_req.handle;
    gbmbo->bo_destroy = msmgbm_bo_destroy;
    gbmbo->bo_get_fd= msmgbm_bo_get_fd;
    gbmbo->bo_get_device = msmgbm_bo_get_device;
    gbmbo->bo_write = msmgbm_bo_write;
    msm_gbmbo->device = msm_dev;
    msm_gbmbo->current_state =  GBM_BO_STATE_FREE;
    msm_gbmbo->magic = QCMAGIC;
    msm_gbmbo->name = name;
    //msm_gbmbo->size = gem_open.size;

    return gbmbo;
}


int msmgbm_bo_get_name(struct gbm_bo* bo)
{
    struct msmgbm_bo *msm_gbmbo = to_msmgbm_bo(bo);
    struct ion_fd_data fd_data;
    struct drm_prime_handle drm_args;
    int ret;


    if(NULL == msm_gbmbo){
        fprintf(stderr,"%s(%d): INVALID BO pointer\n",__func__,__LINE__);
        return -1;
    }

    if(0 == msm_gbmbo->name)
    {
        memset(&drm_args, 0, sizeof(drm_args));
        drm_args.handle = msm_gbmbo->base.handle.u32;
#if 0
        ret = ioctl(msm_gbmbo->device->fd, DRM_IOCTL_PRIME_HANDLE_TO_FD, &drm_args);
        if(ret)
        {
            fprintf(stderr,"%s(%d): DRM_IOCTL_PRIME_HANDLE_TO_FD failed!!!!! error = %d\n",
                                                                    __func__,__LINE__,ret);
            return -1;
        }
#endif
        msm_gbmbo->name = bo->ion_fd;
    }
    return msm_gbmbo->name;
}



//$ How are we planning to expose to the clients the var args usage
int msmgbm_perform(int operation, ... )
{
    int res = GBM_ERROR_UNSUPPORTED;
    va_list args;


    va_start(args, operation);

    switch (operation){
        case GBM_PERFORM_GET_SURFACE_WIDTH:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                uint32_t *width  = va_arg(args, uint32_t *);

                struct msmgbm_surface* msmgbm_surf = to_msmgbm_surface(gbm_surf);

                if(msmgbm_surf != NULL && msmgbm_surf->magic == QCMAGIC){
                    *width=gbm_surf->width;
                     res=GBM_ERROR_NONE;
                }
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;

        case GBM_PERFORM_GET_SURFACE_HEIGHT:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                uint32_t *height  = va_arg(args, uint32_t *);

                struct msmgbm_surface* msmgbm_surf = to_msmgbm_surface(gbm_surf);

                if(msmgbm_surf != NULL && msmgbm_surf->magic == QCMAGIC){
                    *height=gbm_surf->height;
                     res=GBM_ERROR_NONE;
                }
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;

        case GBM_PERFORM_GET_SURFACE_FORMAT:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                uint32_t *format  = va_arg(args, uint32_t *);

                struct msmgbm_surface* msmgbm_surf = to_msmgbm_surface(gbm_surf);

                if(msmgbm_surf != NULL && msmgbm_surf->magic == QCMAGIC){
                    *format=gbm_surf->format;
                     res=GBM_ERROR_NONE;
                }
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;

        case GBM_PERFORM_SET_SURFACE_FRONT_BO:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);

                res=msmgbm_surface_set_front_bo(gbm_surf, gbo);
            }
            break;

        case GBM_PERFORM_GET_SURFACE_FREE_BO:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                struct gbm_bo **gbo= va_arg(args,struct gbm_bo **);

                *gbo=msmgbm_surface_get_free_bo(gbm_surf);
                if(*gbo)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_VALUE;
            }
            break;
        case GBM_PERFORM_VALIDATE_SURFACE:
            {
                struct gbm_surface *gbm_surf= va_arg(args,struct gbm_surface *);
                res=msmgbm_validate_surface(gbm_surf);
            }
            break;
        case GBM_PERFORM_CPU_MAP_FOR_BO:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                void **map_addr_handle= va_arg(args,void **);

                *map_addr_handle=msmgbm_bo_cpu_map(gbo);
                if(*map_addr_handle)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_VALUE;
            }
            break;
        case GBM_PERFORM_CPU_UNMAP_FOR_BO:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);

                res=msmgbm_bo_cpu_unmap(gbo);
            }
            break;
        case GBM_PERFORM_GET_GPU_ADDR_FOR_BO:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                uint64_t *gpu_addr= va_arg(args,uint64_t *);
                struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(gbo);

                if(msm_gbm_bo!=NULL) {
                    *gpu_addr=msm_gbm_bo->gpuaddr;
                    res=GBM_ERROR_NONE;
                }
                else
                    res=GBM_ERROR_BAD_VALUE;
            }
            break;
        case GBM_PERFORM_SET_GPU_ADDR_FOR_BO:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                uint64_t gpu_addr= va_arg(args,uint64_t);
                struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(gbo);

                if(msm_gbm_bo!=NULL) {
                    msm_gbm_bo->gpuaddr=gpu_addr;
                    res=GBM_ERROR_NONE;
                }
                else
                    res=GBM_ERROR_BAD_VALUE;
            }
            break;
        case GBM_PERFORM_GET_BO_SIZE:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                size_t* size= va_arg(args,size_t*);

                *size=msmgbm_bo_get_size(gbo);
                if(*size)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;
        case GBM_PERFORM_GET_BO_NAME:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                int* name= va_arg(args,int*);

                *name=msmgbm_bo_get_name(gbo);
                if(*name > 0)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;
        case GBM_PERFORM_IMPORT_BO_FROM_NAME:
            {
                struct gbm_device *gbm_dev= va_arg(args,struct gbm_device *);
                struct gbm_bo **gbo= va_arg(args,struct gbm_bo **);
                int name= va_arg(args,int);

                *gbo=NULL;
                *gbo=msmgbm_bo_import_from_name(gbm_dev,name);
                if(*gbo)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;
        case GBM_PERFORM_GET_DRM_DEVICE_MAGIC:
            {
                struct gbm_device *gbm_dev= va_arg(args,struct gbm_device *);
                drm_magic_t *magic_id= va_arg(args,drm_magic_t*);

                *magic_id=msmgbm_device_get_magic(gbm_dev);
                if(*magic_id)
                    res=GBM_ERROR_NONE;
                else
                    res=GBM_ERROR_BAD_HANDLE;
            }
            break;
        case GBM_PERFORM_AUTH_DRM_DEVICE_MAGIC:
            {
                struct gbm_device *gbm_dev= va_arg(args,struct gbm_device *);
                drm_magic_t magic_id= va_arg(args,drm_magic_t);

                res=msmgbm_device_authenticate_magic(gbm_dev,magic_id);
            }
            break;
        case GBM_PERFORM_GET_DRM_DEVICE_NAME:
            {
                char *drm_dev_name= va_arg(args,char *);
                strcpy(drm_dev_name, DRM_DEVICE_NAME);
                res=GBM_ERROR_NONE;
            }
            break;
        case GBM_PERFORM_VALIDATE_DEVICE:
            {
                struct gbm_device *gbm_dev= va_arg(args,struct gbm_device *);
                res=msmgbm_validate_device(gbm_dev);
            }
            break;
        case GBM_PERFORM_GET_METADATA:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                int paramType= va_arg(args,int);
                void* param= va_arg(args,void*);
                GBM_DBG_LOG(stderr,"%s(%d): Passed param address & value = 0x%x, 0x%x\n",__func__,__LINE__,
                                                           (unsigned int *)param,*(unsigned int *)param);
                res=msmgbm_get_metadata(gbo,paramType,param);
            }
            break;
        case GBM_PERFORM_SET_METADATA:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                int paramType= va_arg(args,int);
                void* param= va_arg(args,void*);
                GBM_DBG_LOG(stderr,"%s(%d): Passed param address & value = 0x%x, 0x%x\n",__func__,__LINE__,
                                                           (unsigned int *)param,*(unsigned int *)param);

                res=msmgbm_set_metadata(gbo,paramType,param);
            }
            break;
        case GBM_PERFORM_GET_UBWC_STATUS:
            {
                struct gbm_device *gbm_dev= va_arg(args,struct gbm_device *);
                unsigned int magic_id= va_arg(args,unsigned int);

                res=msmgbm_validate_device(gbm_dev);
            }
            break;
        case GBM_PERFORM_GET_YUV_PLANE_INFO:
            {
                struct gbm_bo *gbo= va_arg(args,struct gbm_bo *);
                generic_buf_layout_t *buf_lyt= va_arg(args,generic_buf_layout_t *);

                res=msmgbm_yuv_plane_info(gbo,buf_lyt);
            }
            break;
         default:
            break;
    }
    va_end(args);
    return res;
}




int msmgbm_set_metadata(struct gbm_bo *gbo, int paramType,void *param) {
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(gbo);
    struct meta_data_t *data=NULL;
    size_t size=0;
    void *base;
    int res=GBM_ERROR_NONE;

    if(!msm_gbm_bo)
        return GBM_ERROR_BAD_HANDLE;

    if((gbo->ion_metadata_fd) <= 0)
        return GBM_ERROR_BAD_HANDLE;

    size=ROUND_UP_PAGESIZE(sizeof(struct meta_data_t));

    if(!base)
    {
        base = mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_SHARED,gbo->ion_metadata_fd, 0);
        if (base == MAP_FAILED) {
            fprintf(stderr,"%s(%d): Map failed \n %s\n",__func__,__LINE__,strerror(errno));
            return GBM_ERROR_BAD_HANDLE;
        }
    }

    data = (struct meta_data_t *)base;

    // If parameter is NULL reset the specific MetaData Key
    if (!param)
       data->operation &= ~paramType;

    data->operation |= paramType;

    GBM_DBG_LOG(stderr,"%s(%d): operation Enabled %d\n",__func__,__LINE__,data->operation);
    GBM_DBG_LOG(stderr,"%s(%d): Passed param address & value = 0x%x, 0x%x\n",__func__,__LINE__,
                                               (unsigned int *)param,*(unsigned int *)param);


    switch (paramType) {
        case GBM_METADATA_SET_INTERLACED:
             data->interlaced = *((unsigned int *)param);
             break;
        case GBM_METADATA_SET_REFRESH_RATE:
             data->refresh_rate = *((float *)param);
             break;
        case GBM_METADATA_SET_COLOR_SPACE:
             data->color_space = *((int *)param);
             break;
        case GBM_METADATA_SET_MAP_SECURE_BUFFER:
             data->map_secure_buffer = *((uint32_t *)param);
             break;
        case GBM_METADATA_SET_S3DFORMAT:
             data->s3d_format = *((uint32_t *)param);
             break;
        case GBM_METADATA_SET_LINEAR_FORMAT:
             data->linear_format = *((uint32_t *)param);
             break;
        case GBM_METADATA_SET_IGC:
             data->igc = *((int *)param);
             break;
        default:
            fprintf(stderr,"%s(%d): Operation currently not supported\n",__func__,__LINE__);
            res=GBM_ERROR_UNSUPPORTED;
            break;
    }
    if(munmap(base, size)){
        fprintf(stderr,"%s:failed to unmap ptr %p\n%s\n", __func__,(void*)base,strerror(errno));
        res=GBM_ERROR_BAD_VALUE;
    }
    return res;
}


int msmgbm_get_metadata(struct gbm_bo *gbo, int paramType,void *param) {
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(gbo);
    struct meta_data_t *data=NULL;
    size_t size=0;
    void *base;
    int res=GBM_ERROR_NONE;

    if(!msm_gbm_bo)
        return GBM_ERROR_BAD_HANDLE;

    if((gbo->ion_metadata_fd) <= 0)
        return GBM_ERROR_BAD_HANDLE;


    //Calculate the size for mapping the structure
    size=ROUND_UP_PAGESIZE(sizeof(struct meta_data_t));

    base=msm_gbm_bo->mt_cpuaddr;

    if(!base)
    {
        base = mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_SHARED,gbo->ion_metadata_fd, 0);
        if (base == MAP_FAILED) {
            fprintf(stderr,"%s(%d): Map failed \n %s\n",__func__,__LINE__,strerror(errno));
            return GBM_ERROR_BAD_HANDLE;
        }
    }

    data = (struct meta_data_t *)base;

    if (!param) {
        fprintf(stderr,"%s(%d): Null or Invalid Param Pointer\n",__func__,__LINE__);
        return GBM_ERROR_BAD_HANDLE;
    }

    switch (paramType) {
        case GBM_METADATA_GET_INTERLACED:
            *((uint32_t *)param) = data->interlaced;
            break;
        case GBM_METADATA_GET_REFRESH_RATE:
            *((float *)param) = data->refresh_rate;
            break;
        case GBM_METADATA_GET_COLOR_SPACE:
            *((int *)param) = data->color_space;
            break;
        case GBM_METADATA_GET_MAP_SECURE_BUFFER:
            *((uint32_t *)param) = data->map_secure_buffer;
            break;
        case GBM_METADATA_GET_S3DFORMAT:
            *((uint32_t *)param) = data->s3d_format;
            break;
        case GBM_METADATA_GET_LINEAR_FORMAT:
            *((uint32_t *)param) = data->linear_format;
            break;
        case GBM_METADATA_GET_IGC:
            *((int *)param) = data->igc;
            break;
        default:
            fprintf(stderr,"%s(%d): Operation currently not supported\n",__func__,__LINE__);
            res=GBM_ERROR_UNSUPPORTED;
            break;
    }
    if(munmap(base, size)){
        fprintf(stderr,"%s(%d): Map failed \n %s\n",__func__,__LINE__,strerror(errno));
        res=GBM_ERROR_BAD_VALUE;
    }

    return res;
}


void get_yuv_sp_plane_info(uint32_t base, int width, int height, int bpp,
                       generic_buf_layout_t *buf_lyt)
{
    unsigned int ystride, cstride;

    ystride=width * bpp;
    cstride=width * bpp;

    buf_lyt->pixel_format;
    buf_lyt->num_planes=MAX_YUV_PLANES;

    buf_lyt->planes[0].top_left=(void*)base; //base address
    buf_lyt->planes[1].top_left=(void*)(base + ystride * height);
    buf_lyt->planes[2].top_left=(void*)(base + ystride * height + YUV_420_SP_BPP);
    buf_lyt->planes[0].v_increment=ystride; //stride     in bytes
    buf_lyt->planes[1].v_increment=cstride;
    buf_lyt->planes[2].v_increment=cstride;
    buf_lyt->planes[0].h_increment=CHROMA_STEP*bpp; //chroma step
    buf_lyt->planes[1].h_increment=CHROMA_STEP*bpp;
    buf_lyt->planes[2].h_increment=CHROMA_STEP*bpp;

}


int msmgbm_yuv_plane_info(struct gbm_bo *gbo,generic_buf_layout_t *buf_lyt){
    struct msmgbm_bo *msm_gbm_bo = to_msmgbm_bo(gbo);
    void *base;
    int res=GBM_ERROR_NONE;
    unsigned int ystride, cstride;


    if(!msm_gbm_bo || !buf_lyt)
        return GBM_ERROR_BAD_HANDLE;

    //If already mapped to the current process, then will use the same
    base=msm_gbm_bo->cpuaddr;

    if(!base)
    {
        base = mmap(NULL, gbo->size, PROT_READ|PROT_WRITE, MAP_SHARED,gbo->ion_fd, 0);
        if (base == MAP_FAILED) {
            fprintf(stderr,"%s(%d): Map failed \n %s\n",__func__,__LINE__,strerror(errno));
            return GBM_ERROR_BAD_HANDLE;
        }
    }

     switch(gbo->format){
       //Semiplanar
        default:
        case GBM_FORMAT_YCbCr_420_SP:
        case GBM_FORMAT_YCrCb_420_SP:
        case GBM_FORMAT_YCbCr_420_SP_VENUS:
        case GBM_FORMAT_NV12:
        case GBM_FORMAT_NV12_ENCODEABLE: //Same as YCbCr_420_SP_VENUS
             get_yuv_sp_plane_info(base, gbo->width, gbo->height,YUV_420_SP_BPP,buf_lyt);
             break;
     }

    return res;
}






