.PHONY: demo test test-demo firmware check
demo:
	python3 tools/package_demo.py

test-demo: demo
	python3 tools/test_demo.py

firmware:
	$(MAKE) -C software/firmware build-wifi-only

test:
	./software/firmware/scripts/run_host_tests.sh
	cd software/receiver && python3 -m unittest

check: firmware test test-demo
