# BMCU Klipper Makefile

CC = gcc
CFLAGS = -Wall -O2
SRC_DIR = src
BUILD_DIR = build

# 主要工具
TARGETS = bmcu_comm test_ams_lite_init save_raw_stream capture_raw_realtime

all: $(TARGETS)

bmcu_comm: $(SRC_DIR)/bmcu_comm.c
	$(CC) $(CFLAGS) -o $@ $<

test_ams_lite_init: $(SRC_DIR)/test_ams_lite_init.c
	$(CC) $(CFLAGS) -o $@ $<

save_raw_stream: $(SRC_DIR)/save_raw_stream.c
	$(CC) $(CFLAGS) -o $@ $<

capture_raw_realtime: $(SRC_DIR)/capture_raw_realtime.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGETS) *.o

install:
	@echo "安装功能待实现"

.PHONY: all clean install
