CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -Iinclude
 
SRC_DIR  := src
OBJ_DIR  := build
 
SRCS     := $(wildcard $(SRC_DIR)/*.cpp)
OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))
 
TARGET   := chat-client
 
.PHONY: all clean run
 
all: $(TARGET)
 
$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDLIBS)
 
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@
 
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)
 
clean:
	rm -rf $(OBJ_DIR) $(TARGET)
 
run: all
	./$(TARGET)
 
