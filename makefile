all: clean build

build:
	cmake -S . -B build 
	cmake --build build -j$(JOBS)

clean:
	rm -rf build

run:
	./build/RTOS_extension