CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -Wshadow -O1 -g
CORE = components/volt_core
SRCS = $(CORE)/volt_gmlan.c $(CORE)/volt_mesh.c $(CORE)/volt_mqtt.c $(CORE)/volt_power.c tests/test_main.c

.PHONY: test clean
test: build-host/test_main
	./build-host/test_main

build-host/test_main: $(SRCS) $(wildcard $(CORE)/include/*.h)
	@mkdir -p build-host
	$(CC) $(CFLAGS) -I$(CORE)/include $(SRCS) -o $@

clean:
	rm -rf build-host
