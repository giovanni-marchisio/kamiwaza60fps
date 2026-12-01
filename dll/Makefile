ifeq ($(OS),Windows_NT)
	CXX		:= g++
	MKDIR	:= mkdir
	RM		:= del /Q
else
	CXX		:= x86_64-w64-mingw32-g++
	MKDIR	:= mkdir -p
	RM		:= rm -f
endif

CXXFLAGS	:= -shared -O2 -Wall -I./src/
LDFLAGS		:= -static
LDLIBS		:= ./src/minhook/minhook.a -ld3d11 -ldxgi

SRC			:= ./src/dllmain.cpp \
				  ./src/dummy/*.cpp \
				  ./src/memory/*.cpp \
				  ./src/hook/*.cpp \
				  ./src/fps/*.cpp \
				  ./src/log/*.cpp
DEF			:= ./dwmapi.def
BUILD		:= ./build/
TARGET		:= ./build/dwmapi.dll
DIAG_TARGET	:= ./build/dwmapi.diag.dll

.PHONY: all diag clean

all: $(TARGET)

$(TARGET):	$(SRC) $(DEF)
	$(MKDIR) $(BUILD)
	$(CXX) $(CXXFLAGS) $(SRC) $(DEF) -o $(TARGET) $(LDFLAGS) $(LDLIBS)

# Phase 3 diagnostic build: identical code, distinct output name so it can
# be dropped into the game folder (renamed dwmapi.dll) without clobbering
# the tested build/dwmapi.dll.
diag: $(DIAG_TARGET)

$(DIAG_TARGET):	$(SRC) $(DEF)
	$(MKDIR) $(BUILD)
	$(CXX) $(CXXFLAGS) $(SRC) $(DEF) -o $(DIAG_TARGET) $(LDFLAGS) $(LDLIBS)

clean:
	$(RM) $(TARGET) $(DIAG_TARGET)
