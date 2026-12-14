# C Minor compiler — canonical Linux build uses GNU Flex + GNU Bison.

CC       ?= gcc
CFLAGS   ?= -std=c11 -Wall -Wextra -Wno-unused-function -O0 -g
LDFLAGS  ?=

SRC_DIR  = src
GEN_DIR  = generated
OBJ_DIR  = obj
BIN_DIR  = ..

# Default: Flex+Bison on non-Windows; handwritten fallback on Windows MinGW.
ifeq ($(OS),Windows_NT)
  USE_FLEX_BISON ?= 0
else
  USE_FLEX_BISON ?= 1
endif

COMMON_SRCS = \
	$(SRC_DIR)/diagnostics.c \
	$(SRC_DIR)/source.c \
	$(SRC_DIR)/token.c \
	$(SRC_DIR)/ast.c \
	$(SRC_DIR)/symbol_table.c \
	$(SRC_DIR)/scope.c \
	$(SRC_DIR)/process.c \
	$(SRC_DIR)/lexer_support.c \
	$(SRC_DIR)/parser_rd.c \
	$(SRC_DIR)/semantic.c \
	$(SRC_DIR)/ir.c \
	$(SRC_DIR)/ir_builder.c \
	$(SRC_DIR)/ir_printer.c \
	$(SRC_DIR)/llvm_lowering.c \
	$(SRC_DIR)/backend.c \
	$(SRC_DIR)/compiler.c \
	$(SRC_DIR)/driver.c \
	$(SRC_DIR)/main.c \
	$(SRC_DIR)/c17/c17_lex.c \
	$(SRC_DIR)/c17/c17_pp.c \
	$(SRC_DIR)/c17/c17_headers.c \
	$(SRC_DIR)/c17/c17_type.c \
	$(SRC_DIR)/c17/c17_parse.c \
	$(SRC_DIR)/c17/c17_dump.c \
	$(SRC_DIR)/c17/c17_sema.c \
	$(SRC_DIR)/c17/c17_ir.c \
	$(SRC_DIR)/c17/c17_llvm.c \
	$(SRC_DIR)/c17/c17_opt.c \
	$(SRC_DIR)/c17/c17_driver.c

ifeq ($(USE_FLEX_BISON),1)
  CPPFLAGS = -Iinclude -I$(GEN_DIR) -D_POSIX_C_SOURCE=200809L -DCMINOR_USE_FLEX_BISON=1
  EXTRA_SRCS = $(SRC_DIR)/parse_fb.c $(SRC_DIR)/flex_tokenize.c
  ALL_C_SRCS = $(COMMON_SRCS) $(EXTRA_SRCS)
  GEN_OBJS = $(OBJ_DIR)/lex.yy.o $(OBJ_DIR)/parser.tab.o
else
  CPPFLAGS = -Iinclude -I$(SRC_DIR) -D_POSIX_C_SOURCE=200809L
  EXTRA_SRCS = $(SRC_DIR)/parser_bison_stubs.c $(SRC_DIR)/flex_tokenize.c
  ALL_C_SRCS = $(COMMON_SRCS) $(EXTRA_SRCS)
  GEN_OBJS =
endif

# mingw32-make runs recipes with cmd.exe when no sh.exe is on PATH (e.g. from
# PowerShell); "mkdir -p" only works under sh, so pick a portable command.
ifeq ($(shell echo %OS%),Windows_NT)
  MKDIR_P = if not exist "$(subst /,\,$(1))" mkdir "$(subst /,\,$(1))"
else
  MKDIR_P = mkdir -p $(1)
endif

OBJS = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(ALL_C_SRCS)) $(GEN_OBJS)

.PHONY: all clean test demo verify sanitizer flex-bison versions

all: $(BIN_DIR)/cminorcc

$(BIN_DIR)/cminorcc: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	@$(call MKDIR_P,$(patsubst %/,%,$(dir $@)))
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJ_DIR)/lex.yy.o: $(GEN_DIR)/lex.yy.c $(GEN_DIR)/parser.tab.h | $(OBJ_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJ_DIR)/parser.tab.o: $(GEN_DIR)/parser.tab.c $(GEN_DIR)/parser.tab.h | $(OBJ_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJ_DIR) $(GEN_DIR):
	$(call MKDIR_P,$@)

ifeq ($(USE_FLEX_BISON),1)
$(GEN_DIR)/parser.tab.c $(GEN_DIR)/parser.tab.h: $(SRC_DIR)/parser.y | $(GEN_DIR)
	bison -d -o $(GEN_DIR)/parser.tab.c $(SRC_DIR)/parser.y

$(GEN_DIR)/lex.yy.c: $(SRC_DIR)/lexer.l $(GEN_DIR)/parser.tab.h | $(GEN_DIR)
	flex -o $(GEN_DIR)/lex.yy.c $(SRC_DIR)/lexer.l

$(OBJS): $(GEN_DIR)/lex.yy.c $(GEN_DIR)/parser.tab.c
endif

flex-bison: $(GEN_DIR)/lex.yy.c $(GEN_DIR)/parser.tab.c

sanitizer: CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
sanitizer: LDFLAGS += -fsanitize=address,undefined
sanitizer: clean all

versions:
	@echo "CC=$$( $(CC) --version | head -n1 )"
	@command -v flex >/dev/null && flex --version || echo "flex: missing"
	@command -v bison >/dev/null && bison --version | head -n1 || echo "bison: missing"
	@command -v llc >/dev/null && llc --version | head -n3 || echo "llc: missing"
	@command -v python3 >/dev/null && python3 --version || echo "python3: missing"
	@uname -a || true
	@echo "USE_FLEX_BISON=$(USE_FLEX_BISON)"

clean:
	rm -rf $(OBJ_DIR) $(GEN_DIR) $(BIN_DIR)/cminorcc $(BIN_DIR)/cminorcc.exe build

test:
	cd .. && python3 tests/run_tests.py

demo:
	cd .. && sh scripts/run_demo.sh

verify: all test demo
