.PHONY: build install test stress run
build:
	./build.sh
install:
	./install.sh
test:
	./tests/check.sh
stress:
	mkdir -p build
	cc -O3 -std=c11 -pthread tests/webp-stress.c -L"$$(brew --prefix webp)/lib" -lwebp -o build/webp-stress
	build/webp-stress 4 1000
run: build
	open build/Mars.app
