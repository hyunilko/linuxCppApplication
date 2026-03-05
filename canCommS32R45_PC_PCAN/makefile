# Makefile for PCANBasic CAN-FD transfer (C++)
# Files:
#   main.cpp
#   pcan_fd_transfer.cpp
#   pcan_fd_transfer.h
#
# Build:
#   make
# Run:
#   ./pcan_fd_test
#
# If PCANBasic is not in default paths:
#   make PCAN_INC=/path/to/include PCAN_LIB=/path/to/lib

CXX      := g++
CXXFLAGS := -O2 -std=c++17 -Wall -Wextra -Wpedantic
LDFLAGS  :=
LDLIBS   := -lpcanbasic

TARGET   := pcan_fd_test
SRCS     := main.cpp pcan_fd_transfer.cpp
OBJS     := $(SRCS:.cpp=.o)

# Optional override paths (e.g., /usr/local/include, /usr/local/lib)
PCAN_INC ?=
PCAN_LIB ?=

ifeq ($(strip $(PCAN_INC)),)
  INCFLAGS :=
else
  INCFLAGS := -I$(PCAN_INC)
endif

ifeq ($(strip $(PCAN_LIB)),)
  LIBFLAGS :=
else
  LIBFLAGS := -L$(PCAN_LIB)
endif

.PHONY: all clean print-vars

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBFLAGS) $(LDLIBS)

%.o: %.cpp pcan_fd_transfer.h
	$(CXX) $(CXXFLAGS) $(INCFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(TARGET)

print-vars:
	@echo "CXX=$(CXX)"
	@echo "CXXFLAGS=$(CXXFLAGS)"
	@echo "PCAN_INC=$(PCAN_INC)"
	@echo "PCAN_LIB=$(PCAN_LIB)"