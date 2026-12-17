# Build and flash the firmwares. Run `make` or `make help` for the list of commands.
#
# Override on the command line when needed, e.g.:
#   make demo-flash PORT=/dev/cu.usbmodem11201
# With two boards plugged in PORT is required: `make ports` lists them.

SHELL := /bin/bash

IDF_ACTIVATE ?= $(HOME)/.espressif/tools/activate_idf_v6.1.1.sh
PORT         ?= $(firstword $(wildcard /dev/cu.usbmodem*))

COLL  := $(CURDIR)/apps/coll
SEC   := $(CURDIR)/apps/sec
SIM   := $(CURDIR)/tools/simulator
HELLO := $(CURDIR)/examples/hello_world

# idf.py inside the ESP-IDF environment
IDF = source $(IDF_ACTIVATE) >/dev/null && idf.py
# The demo is the COLL firmware built with COLL_DEMO, kept in its own build folder
DEMO_ARGS = -C $(COLL) -B $(COLL)/build_demo -DSDKCONFIG=$(COLL)/build_demo/sdkconfig -DCOLL_DEMO=1
PORT_ARG  = $(if $(PORT),-p $(PORT),)

.DEFAULT_GOAL := help
.PHONY: help ports \
        demo-build demo-flash demo-monitor demo-run \
        coll-build coll-flash coll-monitor coll-run coll-menuconfig \
        sec-build sec-flash sec-monitor sec-run sec-menuconfig \
        hello-build hello-flash hello-monitor \
        sim-sec sim-coll \
        clean

help: ## Show this list
	@grep -hE '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F ':.*## ' '{printf "  make %-16s %s\n", $$1, $$2}'
	@echo
	@echo "  Board port: $(if $(PORT),$(PORT),none found - plug the board in or pass PORT=...)"
	@echo "  With two boards plugged in, choose one: make sec-flash PORT=... (see make ports)"

ports: ## List the serial ports of connected boards
	@ls /dev/cu.usbmodem* 2>/dev/null || echo "no board found"

demo-build: ## COLL demo (random readings): build
	$(IDF) $(DEMO_ARGS) build

demo-flash: ## COLL demo: build and flash
	$(IDF) $(DEMO_ARGS) $(PORT_ARG) flash

demo-monitor: ## COLL demo: show the serial log (exit with Ctrl+])
	$(IDF) $(DEMO_ARGS) $(PORT_ARG) monitor

demo-run: ## COLL demo: build, flash and show the serial log
	$(IDF) $(DEMO_ARGS) $(PORT_ARG) flash monitor

coll-build: ## COLL firmware: build
	$(IDF) -C $(COLL) build

coll-flash: ## COLL firmware: build and flash
	$(IDF) -C $(COLL) $(PORT_ARG) flash

coll-monitor: ## COLL firmware: show the serial log
	$(IDF) -C $(COLL) $(PORT_ARG) monitor

coll-run: ## COLL firmware: build, flash and show the serial log
	$(IDF) -C $(COLL) $(PORT_ARG) flash monitor

coll-menuconfig: ## COLL firmware: open the configuration menu
	$(IDF) -C $(COLL) menuconfig

sec-build: ## SEC firmware: build
	$(IDF) -C $(SEC) build

sec-flash: ## SEC firmware: build and flash
	$(IDF) -C $(SEC) $(PORT_ARG) flash

sec-monitor: ## SEC firmware: show the serial log
	$(IDF) -C $(SEC) $(PORT_ARG) monitor

sec-run: ## SEC firmware: build, flash and show the serial log
	$(IDF) -C $(SEC) $(PORT_ARG) flash monitor

sec-menuconfig: ## SEC firmware: open the configuration menu
	$(IDF) -C $(SEC) menuconfig

hello-build: ## hello_world example: build
	$(IDF) -C $(HELLO) build

hello-flash: ## hello_world example: build and flash
	$(IDF) -C $(HELLO) $(PORT_ARG) flash

hello-monitor: ## hello_world example: show the serial log
	$(IDF) -C $(HELLO) $(PORT_ARG) monitor

sim-sec: ## Simulator: this computer acts as SEC and prints what COLL sends (Ctrl+C stops)
	cd $(SIM) && go run . -mode sec $(if $(SIM_PORT),-port $(SIM_PORT),)

sim-coll: ## Simulator: this computer acts as COLL and sends random readings to SEC (Ctrl+C stops)
	cd $(SIM) && go run . -mode coll $(if $(SEC_URL),-url $(SEC_URL),)

clean: ## Delete all build output and generated configuration (keeps downloaded components)
	rm -rf $(COLL)/build $(COLL)/build_demo $(SEC)/build $(HELLO)/build
	rm -f $(COLL)/sdkconfig $(SEC)/sdkconfig $(HELLO)/sdkconfig
