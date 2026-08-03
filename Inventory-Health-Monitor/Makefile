CXX = arm-linux-gnueabi-g++

CXXFLAGS = -std=c++20 \
-I$(HOME)/sdbusplus/include

LDFLAGS = \
-L$(HOME)/arm-sysroot/lib \
-lsdbusplus_arm \
-lsystemd \
-Wl,-rpath,/usr/lib \
-Wl,--dynamic-linker=/lib/ld-linux.so.3

TARGET = inventory_health_monitor_arm

SRC = src/inventory_health_monitor.cpp

all:
	$(CXX) $(SRC) -o $(TARGET) $(CXXFLAGS) $(LDFLAGS)

clean:
	rm -f $(TARGET)
