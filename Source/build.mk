# Vulpine 1.0.1 for Windows x86. MinGW-w64 with the POSIX thread model.
CXX = i686-w64-mingw32-g++-posix
CC = i686-w64-mingw32-gcc-posix
WINDRES = i686-w64-mingw32-windres
OUT = obj
FILES = $(wildcard *.cpp)
OBJS = $(OUT)/vulpine_version.o $(FILES:%.cpp=$(OUT)/%.o) $(patsubst %.c,$(OUT)/%.o,$(wildcard *.c))
COMMON = -m32 -O2 -DNDEBUG -DWIN32 -D_WINDOWS -D_CRT_SECURE_NO_WARNINGS -DNOMINMAX -msse2 -I. -Imetamod-p -Ihlsdk/common -Ihlsdk/dlls -Ihlsdk/engine -Ihlsdk/pm_shared -ffunction-sections -fdata-sections -MMD -MP
all: vulpine.dll
$(OUT):
	mkdir -p $@
$(OUT)/vulpine_version.o: vulpine_version.rc | $(OUT)
	$(WINDRES) --preprocessor=$(CC) --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -i $< -O coff -o $@
$(OUT)/%.o: %.cpp | $(OUT)
	$(CXX) $(COMMON) -std=gnu++17 -Wno-write-strings -fno-exceptions -fno-rtti -fno-threadsafe-statics -c $< -o $@
$(OUT)/%.o: %.c | $(OUT)
	$(CC) $(COMMON) -c $< -o $@
vulpine.dll: $(OBJS) exports.def
	$(CXX) -shared -static -static-libstdc++ -static-libgcc -Wl,--gc-sections,--no-insert-timestamp,--kill-at -s -o $@ exports.def $(OBJS) -lws2_32
-include $(wildcard $(OUT)/*.d)
