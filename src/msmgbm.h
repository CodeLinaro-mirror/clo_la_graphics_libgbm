//******************************************************************************************************************************
// Copyright (c) 2014 Qualcomm Technologies, Inc.  All Rights Reserved.
// Qualcomm Technologies Proprietary and Confidential.
//******************************************************************************************************************************

#ifndef GBMMSM_H_
#define GBMMSM_H_
#ifdef __cplusplus
extern "C" {
#endif

//#include <config.h>
#include <stdint.h>
#include <stddef.h>
#include<gbm.h>

#define NUM_BACK_BUFFERS 3
#define MAX_NUM_PLANES 3
#define QCMAGIC 0XDFDFECBA // need to compe up with something unique

/**
 * \file msmgbm.h
 * \brief: Internal header file.(backend structures)
 */

struct msmgbm_device {
   struct gbm_device base;
   uint32_t magic;
   int fd;
};

struct msmgbm_surface {
   struct gbm_surface base;
   uint32_t magic;
   struct msmgbm_device* device;
   struct msmgbm_bo *bo[NUM_BACK_BUFFERS];
#ifndef ALLOCATE_SURFACE_BO_AT_CREATION
   int bo_slot[NUM_BACK_BUFFERS];
#endif
};

/**
 * The allocated buffer object.
 *
 * The members in this structure should not be accessed directly.
 */
struct msmgbm_bo {
   struct gbm_bo base;
   uint32_t magic;
   struct msmgbm_device* device;
   uint32_t numplanes;
   uint32_t offset;
   uint32_t name;
   uint64_t gpuaddr;
   void* cpuaddr;
   size_t size;
   uint32_t current_state;
   uint32_t fbid;
   uint32_t usage;
};

#endif //GBMMSM_H_

