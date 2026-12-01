ifeq ($(OS),Windows_NT)
	CXX		:= g++
	MKDIR	:= mkdir
	RM		:= del /Q
else
	CXX		:= x86_64-w64-mingw32-g++
	MKDIR	:= mkdir -p
	RM		:= rm -f
endif

CXXFLAGS	:= -shared -O2 -Wall -Wextra -I./src/
LDFLAGS		:= -static
LDLIBS		:= -lshell32

SRC			:= ./src/dllmain.cpp \
			   ./src/memory/memory.cpp \
			   ./src/fps/fps.cpp \
			   ./src/log/log.cpp
DEF			:= ./dwmapi.def
BUILD		:= ./build/
TARGET		:= ./build/dwmapi.dll

.PHONY: all clean

all: $(TARGET)

$(TARGET):	$(SRC) $(DEF) $(wildcard ./src/*/*.h)
	$(MKDIR) $(BUILD)
	$(CXX) $(CXXFLAGS) $(SRC) $(DEF) -o $(TARGET) $(LDFLAGS) $(LDLIBS)

clean:
	$(RM) $(TARGET)
