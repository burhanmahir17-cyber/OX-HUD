LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := 0X-HUD
LOCAL_SRC_FILES := main.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)
LOCAL_LDLIBS := -llog -landroid -lGLESv2 -lEGL -ldl -ljnigraphics
include $(BUILD_SHARED_LIBRARY)
