# Vulpine 1.0.1 | GNU Make
# GoldSrc uses a 32-bit plugin even on a 64-bit Linux host.
# Keep the Windows cross-build and its resources in the original build file.
ifneq (,$(filter win32 Windows_NT,$(OSTYPE) $(OS)))
include ../build.mk
else
CC ?= gcc
CXX ?= g++
OUT := obj-linux
TARGET := vulpine.so
INCLUDES := -I. -Imetamod-p -Ihlsdk/common -Ihlsdk/dlls -Ihlsdk/engine -Ihlsdk/pm_shared
COMMON := -m32 -mstackrealign -msse2 -fPIC -O2 -DNDEBUG -ffunction-sections -fdata-sections -MMD -MP
CXXFLAGS_SO := -std=gnu++17 -Wno-write-strings -Wno-attributes -fno-rtti -fno-exceptions -fno-threadsafe-statics -fno-gnu-unique
OBJS := $(patsubst %.cpp,$(OUT)/%.o,$(wildcard *.cpp)) $(patsubst %.c,$(OUT)/%.o,$(wildcard *.c))

.PHONY: all clean check
.DELETE_ON_ERROR:
all: $(TARGET)

# Metamod and the game can export the same API names. Keep our callback
# table bound to this module even when the host loads Metamod globally.
$(TARGET): $(OBJS) linux.exports Makefile
	$(CXX) -m32 -shared -static-libstdc++ -static-libgcc $(LDFLAGS) \
	    -Wl,-Bsymbolic-functions,--version-script=linux.exports,--gc-sections,-z,defs,-z,text,-z,noexecstack,-z,relro,-z,now \
	    -s -o $@ $(OBJS) -ldl -lm

$(OUT):
	mkdir -p $@

$(OUT)/%.o: %.cpp Makefile | $(OUT)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(INCLUDES) $(COMMON) $(CXXFLAGS_SO) -c $< -o $@

$(OUT)/%.o: %.c Makefile | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(INCLUDES) $(COMMON) -c $< -o $@

$(OUT)/linux_load: ../checks/linux_load.cpp Makefile | $(OUT)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(INCLUDES) -m32 -std=gnu++17 -Wno-write-strings -Wno-attributes \
	    -MMD -MP -static-libstdc++ -static-libgcc -rdynamic $(LDFLAGS) -o $@ $< -ldl

check: $(TARGET) $(OUT)/linux_load
	$(RUNNER) $(OUT)/linux_load ./$(TARGET)

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) $(OUT)/linux_load $(OUT)/linux_load.d $(TARGET)

-include $(wildcard $(OUT)/*.d)
endif
