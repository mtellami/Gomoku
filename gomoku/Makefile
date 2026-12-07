.DEFAULT_GOAL := all

NAME := Gomoku
CXX ?= c++
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O3
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic -fPIC -pthread
CPPFLAGS += -Isrc
LDLIBS += -pthread
QT_CFLAGS = $(shell $(PKG_CONFIG) --cflags Qt6Widgets)
QT_LIBS = $(shell $(PKG_CONFIG) --libs Qt6Widgets)
QT_TEST_CFLAGS = $(shell $(PKG_CONFIG) --cflags Qt6Test)
QT_TEST_LIBS = $(shell $(PKG_CONFIG) --libs Qt6Test)

BUILD := .build
CORE := $(addprefix $(BUILD)/src/,game.o search.o session.o)
GUI := $(addprefix $(BUILD)/src/,record.o window.o)
MAIN := $(BUILD)/src/main.o
CORE_TEST := $(BUILD)/tests/core
GUI_TEST := $(BUILD)/tests/gui
OBJECTS := $(CORE) $(GUI) $(MAIN) $(CORE_TEST).o $(GUI_TEST).o

.PHONY: all clean fclean re test benchmark

all: $(NAME)

$(NAME): $(CORE) $(GUI) $(MAIN)
	$(CXX) $(LDFLAGS) $^ $(QT_LIBS) $(LDLIBS) -o $@

$(GUI) $(MAIN): CPPFLAGS += $(QT_CFLAGS)
$(GUI_TEST).o: CPPFLAGS += $(QT_CFLAGS) $(QT_TEST_CFLAGS)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(CORE_TEST): $(CORE) $(CORE_TEST).o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(GUI_TEST): $(CORE) $(GUI) $(GUI_TEST).o
	$(CXX) $(LDFLAGS) $^ $(QT_LIBS) $(QT_TEST_LIBS) $(LDLIBS) -o $@

test: $(NAME) $(CORE_TEST) $(GUI_TEST)
	$(CORE_TEST)
	QT_QPA_PLATFORM=offscreen $(GUI_TEST)

benchmark: $(CORE_TEST)
	$(CORE_TEST) --benchmark

clean:
	$(RM) -r $(BUILD)

fclean: clean
	$(RM) $(NAME)

re:
	$(MAKE) fclean
	$(MAKE) all

-include $(OBJECTS:.o=.d)
