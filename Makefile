# Makefile for MyRedis Cache Implementation
CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra -O2
TARGET = myredis
SOURCES = main.cpp
OBJECTS = $(SOURCES:.cpp=.o)

# Default target
all: $(TARGET)

# Build the executable
$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET)

# Compile source files to object files
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean build files
clean:
	del /Q *.o $(TARGET).exe 2>nul || rm -f *.o $(TARGET)

# Run the program
run: $(TARGET)
	./$(TARGET)

# Install dependencies (if needed)
install:
	@echo "No external dependencies required for this project."

# Show help
help:
	@echo "Available targets:"
	@echo "  all     - Build the executable (default)"
	@echo "  clean   - Remove build files"
	@echo "  run     - Build and run the program"
	@echo "  install - Show dependency info"
	@echo "  help    - Show this help message"

.PHONY: all clean run install help 