CC ?= cc
PKG_CONFIG ?= pkg-config

CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic
CFLAGS += -Isrc -Ithird_party $(shell $(PKG_CONFIG) --cflags glfw3 cglm)

LDFLAGS ?=
LDLIBS := $(shell $(PKG_CONFIG) --libs glfw3 cglm) -lGL -lm

PREFIX ?= /usr/local
