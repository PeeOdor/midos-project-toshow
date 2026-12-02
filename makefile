CXX = g++
CXXFLAGS = -std=c++17 -Wall -Iinclude

SRC = src/*.cpp
TARGET = midos

all:
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

run: all
	./$(TARGET)