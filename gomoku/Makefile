.DEFAULT_GOAL := all

NAME := Gomoku
CXX ?= c++
CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O3
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic -fPIC -pthread
CPPFLAGS += -Isrc
LDLIBS += -pthread
QT_CORE_CFLAGS = $(shell $(PKG_CONFIG) --cflags Qt6Core)
QT_WIDGETS_CFLAGS = $(shell $(PKG_CONFIG) --cflags Qt6Widgets)
QT_WIDGETS_LIBS = $(shell $(PKG_CONFIG) --libs Qt6Widgets)
QT_TEST_CFLAGS = $(shell $(PKG_CONFIG) --cflags Qt6Test)
QT_TEST_LIBS = $(shell $(PKG_CONFIG) --libs Qt6Test)

BUILD := .build
CORE := $(addprefix $(BUILD)/src/core/,board.o position.o session.o)
AI := $(addprefix $(BUILD)/src/ai/,search.o computer_player.o)
UI := $(addprefix $(BUILD)/src/ui/,window.o window_layout.o board_widget.o new_game_dialog.o)
PERSISTENCE := $(BUILD)/src/persistence/record.o
MAIN := $(BUILD)/src/main.o
CORE_TEST := $(BUILD)/tests/core
GUI_TEST := $(BUILD)/tests/gui
OBJECTS := $(CORE) $(AI) $(UI) $(PERSISTENCE) $(MAIN) $(CORE_TEST).o $(GUI_TEST).o
LINT_TARGETS := $(OBJECTS:.o=.lint)

.PHONY: all clean fclean re test benchmark format lint $(LINT_TARGETS)

all: $(NAME)

$(NAME): $(CORE) $(AI) $(UI) $(PERSISTENCE) $(MAIN)
	$(CXX) $(LDFLAGS) $^ $(QT_WIDGETS_LIBS) $(LDLIBS) -o $@

$(PERSISTENCE) $(PERSISTENCE:.o=.lint): CPPFLAGS += $(QT_CORE_CFLAGS)
$(UI) $(MAIN) $(UI:.o=.lint) $(MAIN:.o=.lint): CPPFLAGS += $(QT_WIDGETS_CFLAGS)
$(GUI_TEST).o $(GUI_TEST).lint: CPPFLAGS += $(QT_WIDGETS_CFLAGS) $(QT_TEST_CFLAGS)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(CORE_TEST): $(CORE) $(AI) $(CORE_TEST).o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(GUI_TEST): $(CORE) $(AI) $(UI) $(PERSISTENCE) $(GUI_TEST).o
	$(CXX) $(LDFLAGS) $^ $(QT_WIDGETS_LIBS) $(QT_TEST_LIBS) $(LDLIBS) -o $@

test: $(NAME) $(CORE_TEST) $(GUI_TEST)
	$(CORE_TEST)
	QT_QPA_PLATFORM=offscreen $(GUI_TEST)

benchmark: $(CORE_TEST)
	$(CORE_TEST) --benchmark

format:
	find src tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -exec $(CLANG_FORMAT) -i {} +

lint: $(LINT_TARGETS)

$(LINT_TARGETS): $(BUILD)/%.lint: %.cpp
	$(CLANG_TIDY) --quiet $< -- $(CPPFLAGS) $(CXXFLAGS)

clean:
	$(RM) -r $(BUILD)

fclean: clean
	$(RM) $(NAME)

re:
	$(MAKE) fclean
	$(MAKE) all

-include $(OBJECTS:.o=.d)
