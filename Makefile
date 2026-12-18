CMAKE ?= cmake
BUILD_DIR ?= build
APP_ID := io.github.seuusuario.MdLite
FILE ?=

.PHONY: build run test flatpak-build flatpak-run clean

build:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE) --build $(BUILD_DIR) -j$(nproc)

run: build
	./$(BUILD_DIR)/MdLite $(FILE)

test:
	QT_QPA_PLATFORM=offscreen $(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE) --build $(BUILD_DIR) -j$(nproc)
	ctest --test-dir $(BUILD_DIR) --output-on-failure

flatpak-build:
	flatpak-builder --user --install-deps-from=flathub --force-clean build-flatpak $(APP_ID).yml

flatpak-run:
	flatpak run $(APP_ID)

clean:
	rm -rf $(BUILD_DIR) build-flatpak .flatpak-builder
