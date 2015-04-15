set (LOCAL_PATH ${CMAKE_CURRENT_SOURCE_DIR})
set (ADRENO_PATH ${LOCAL_PATH}/../adreno-core/driver/opengl/esx)
set (WAYLANDBUFFERBACKEND_PATH ${ADRENO_PATH}/eglsubdrivers/wayland)

add_library(gbm-msm SHARED
	src/gbm.c
	src/msmgbm.c
	)

include_directories (src)
include_directories (${SYSROOTINC_PATH})
include_directories (${SYSROOT_INCLUDEDIR})
include_directories (${SYSROOT_INCLUDEDIR}/drm)
include_directories (${WAYLANDBUFFERBACKEND_PATH})

link_libraries (${SYSROOT_LIBDIR})

target_link_libraries (gbm-msm drm wayland-server)

add_definitions (-DALLOCATE_SURFACE_BO_AT_CREATION)
add_definitions (-DBUILD_HAS_WAYLAND_SUPPORT)

install (TARGETS gbm-msm DESTINATION lib)
install (FILES src/gbm.h DESTINATION include)
install (FILES src/gbm_egl.h DESTINATION include)
