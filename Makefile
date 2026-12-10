.PHONY: all build clean test demo verify studio-install studio-test studio-up studio-down web-docs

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

studio-install:
	cd backend && npm install
	cd frontend && npm install

studio-test:
	cd backend && npm test
	cd frontend && npm test

studio-up:
	docker compose build
	docker compose up -d

studio-down:
	docker compose down
