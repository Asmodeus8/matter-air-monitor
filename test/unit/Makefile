UNITY ?= $(IDF_PATH)/components/unity/unity/src
CORE := ../../components/airq
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion -O1 -g -fsanitize=address,undefined \
	-fno-sanitize-recover=all -DUNITY_INCLUDE_FLOAT -I$(UNITY) -I$(CORE)/include
SRCS := test_main.c test_scd4x.c test_pms.c test_airq.c test_sched.c \
	$(CORE)/scd4x.c $(CORE)/pms5003.c $(CORE)/airq.c $(CORE)/pms_sched.c $(UNITY)/unity.c

build/unit_tests: $(SRCS) $(wildcard $(CORE)/include/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) $(SRCS) -o $@ -lm

test: build/unit_tests
	./build/unit_tests

clean:
	rm -rf build

.PHONY: test clean
