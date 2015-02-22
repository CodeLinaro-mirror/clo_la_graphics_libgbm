add_library(gbm-msm SHARED
	src/gbm.c
	src/msmgbm.c
	)

include_directories (src)
include_directories (${SYSROOT_INCLUDEDIR})
include_directories (${SYSROOT_INCLUDEDIR}/drm)

link_libraries (${SYSROOT_LIBDIR})

target_link_libraries (gbm-msm drm)

add_definitions (-DALLOCATE_SURFACE_BO_AT_CREATION)

install (TARGETS gbm-msm DESTINATION lib)
install (FILES src/gbm.h DESTINATION include)
install (FILES src/gbm_egl.h DESTINATION include)
install (FILES src/gbm_priv.h DESTINATION include)
