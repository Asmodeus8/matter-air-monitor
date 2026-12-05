UNITY_DIR ?= build/Unity
UNITY := $(UNITY_DIR)/src
CORE := ../../components/airq
CORE_SRCS := $(CORE)/scd4x.c $(CORE)/pms5003.c $(CORE)/airq.c $(CORE)/pms_sched.c
WARN := -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion -I$(CORE)/include
CFLAGS := $(WARN) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -DUNITY_INCLUDE_FLOAT -I$(UNITY)
SRCS := test_main.c test_scd4x.c test_pms.c test_airq.c test_sched.c $(CORE_SRCS) $(UNITY)/unity.c

build/unit_tests: $(SRCS) $(wildcard $(CORE)/include/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) $(SRCS) -o $@ -lm

$(UNITY)/unity.c:
	git clone -q --depth 1 -b v2.6.1 https://github.com/ThrowTheSwitch/Unity $(UNITY_DIR)

build/libairq.so: $(CORE_SRCS) $(wildcard $(CORE)/include/*.h)
	mkdir -p build
	$(CC) $(WARN) -O2 -shared -fPIC $(CORE_SRCS) -o $@ -lm

test: build/unit_tests
	./build/unit_tests

lib: build/libairq.so

clean:
	rm -rf build

.PHONY: test lib clean
