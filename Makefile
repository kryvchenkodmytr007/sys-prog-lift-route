IMAGE ?= liftroute-220-arm:local

.PHONY: image build clean

image:
	docker build -t $(IMAGE) docker

build: image media
	docker run --rm --name liftroute-220-build --cpus=1 -v "$(CURDIR):/workspace" -w /workspace \
		--user "$(shell id -u):$(shell id -g)" $(IMAGE) \
		make -C firmware all

clean:
	$(MAKE) -C firmware clean

.PHONY: media flash monitor
media:
	@test -e lift.img || dd if=/dev/zero of=lift.img bs=1024 count=8192
flash: build media
	@echo 'VS Code: Wokwi: Start Simulator'
monitor:
	python3 tests/monitor.py

.PHONY: test
test:
	python3 tests/layers.py
	@set -e; dir=$$(mktemp -d); trap 'rm -rf "$$dir"' EXIT; \
	$(CC) -std=c11 -Wall -Wextra -Werror -Ifirmware/Devices -Ifirmware/App \
		firmware/Devices/*.c firmware/App/levels.c firmware/App/route.c tests/check.c -o "$$dir/check"; \
	"$$dir/check"
