include config.mk

SRC := $(wildcard src/*.c src/*/*.c)
OBJ := $(SRC:src/%.c=build/%.o)
DEP := $(OBJ:.o=.d)
BIN := build/hop

TEST_SRC := tests/test.c \
	src/core/input.c \
	src/core/log.c \
	src/core/rng.c \
	src/game/actor.c \
	src/game/bot.c \
	src/game/character.c \
	src/game/combat.c \
	src/game/intro.c \
	src/game/level.c \
	src/game/lan.c \
	src/game/lan_session.c \
	src/game/match.c \
	src/game/moves.c \
	src/game/player.c \
	src/game/projectile.c \
	src/platform/net.c \
	src/gfx/camera.c
TEST_BIN := build/tests

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(TEST_BIN): $(TEST_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) -lm

run: $(BIN)
	./$(BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

check-model: $(BIN)
	./$(BIN) --check-model

asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer" \
		LDFLAGS="-fsanitize=address,undefined"

clean:
	rm -rf build

.PHONY: all run test asan clean

-include $(DEP)
