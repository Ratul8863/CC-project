.PHONY: all build clean test demo verify

all build:
	$(MAKE) -C compiler build

clean:
	$(MAKE) -C compiler clean
	rm -f cminorcc cminorcc.exe

test: build
	python3 tests/run_tests.py

demo: build
	bash scripts/run_demo.sh

verify: test
