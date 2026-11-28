cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "Vita toolchain")
endif()

# Controller app: ds4bt.vpk. Build the kernel plugin first (top-level
# CMakeLists.txt); this links against the stub it generates.
project(ds4bt_app C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "DS4 BT Controller")
set(VITA_TITLEID  "DSBT00001")
set(VITA_VERSION  "01.00")

set(DS4BT_PLUGIN_BUILD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../build" CACHE PATH
  "Build directory of the ds4bt kernel plugin")

add_executable(${PROJECT_NAME}
  main.c
  tape.c
  gesture.c
  gif.c
  ui.c
  gfx.c
  font.c
  libc_min.c
  ../protocol/vita_map.c
  ../protocol/pad_layout.c
)
target_compile_options(${PROJECT_NAME} PRIVATE
  -Wall -Wextra -Werror -O2 -std=gnu99 -ffreestanding
)
# No C library: the app only uses system modules and its own code.
target_link_options(${PROJECT_NAME} PRIVATE -nostdlib -nostartfiles -Wl,-q -Wl,-e,_start)
target_link_libraries(${PROJECT_NAME}
  ${DS4BT_PLUGIN_BUILD_DIR}/ds4bt_stubs/libds4bt_stub.a
  SceCtrl_stub
  SceDisplay_stub
  SceLibKernel_stub
  SceKernelThreadMgr_stub
  SceIofilemgr_stub
  SceMotion_stub
  ScePower_stub
  SceProcessmgr_stub
  SceSysmem_stub
  SceTouch_stub
  gcc
)

vita_create_self(eboot.bin ${PROJECT_NAME} UNSAFE)
vita_create_vpk(ds4bt.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
)
