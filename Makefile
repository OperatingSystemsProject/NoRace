#   make         programı derler (./norace)
#   make tsan    yarış durumu denetimli sürümü derler (./norace-tsan, Linux)
#   make clean   derleme çıktılarını siler

CC       = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L -Isrc -MMD -MP
CFLAGS   = -std=c11 -Wall -Wextra -g -O2 -pthread
LDFLAGS  = -pthread

SRCS      = $(wildcard src/*.c src/common/*.c)
OBJS      = $(SRCS:src/%.c=build/%.o)
TSAN_OBJS = $(SRCS:src/%.c=build/tsan/%.o)

.PHONY: all tsan clean

all: norace

norace: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

tsan: norace-tsan

norace-tsan: $(TSAN_OBJS)
	$(CC) $(LDFLAGS) -fsanitize=thread -o $@ $^

build/tsan/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fsanitize=thread -c -o $@ $<

clean:
	rm -rf build norace norace-tsan norace.exe

# Bir .h dosyası değişince onu kullanan .c dosyaları da yeniden derlensin diye
-include $(OBJS:.o=.d) $(TSAN_OBJS:.o=.d)
