PYTHON ?= python3
JOBS ?= 4

.PHONY: help setup verify-ms2131 verify-lib2027 verify-b31s verify-b30s verify-z6 \
        verify-gate check-non-keil check-docs clean

help:
	@echo "Targets:"
	@echo "  make setup            Verify roms/*.bin and extract build/roms/*.code + assets/"
	@echo "  make check-non-keil   Run non-Keil checks (py_compile, regheader, c51regaudit, s8twin, verify_docs)"
	@echo "  make verify-ms2131    Build and byte-verify flat MS2131 (code + flash)"
	@echo "  make verify-lib2027   Build and byte-verify flat MS2131 LIB V2.0.27 (code + flash)"
	@echo "  make verify-b31s      Verify MS2131S (b31s) place table + modcheck"
	@echo "  make verify-b30s      Verify MS2130S (b30s) place table + modcheck"
	@echo "  make verify-z6        Verify MS2131S ZNXC006 (z6) place table + modcheck + roundtrip"
	@echo "  make verify-gate      Run full regression gate (tools/verify-gate)"
	@echo "  make clean            Remove build/ and assets/ (keeps roms/)"

setup:
	$(PYTHON) tools/setup_roms.py

check-docs:
	$(PYTHON) tools/verify_docs.py --hygiene

check-non-keil:
	$(PYTHON) -m py_compile tools/lib/*.py tools/setup_roms.py tools/verify_docs.py \
		tools/s8oracle.py tools/a51match tools/c51pack tools/c51rows \
		tools/c51regaudit tools/evidence tools/regheader tools/s8link \
		tools/s8image tools/s8place tools/s8match tools/s8cmp \
		tools/s8initcmp tools/s8datacheck tools/s8modcheck tools/s8twin \
		tools/s8order tools/verify-gate
	tools/regheader --target ms2131 --check
	tools/regheader --target b31s --check
	tools/regheader --target b30s --check
	tools/c51regaudit --target ms2131
	tools/c51regaudit --target lib2027
	tools/c51regaudit --target b31s
	tools/c51regaudit --target b30s
	tools/c51regaudit --target z6
	tools/s8twin
	tools/s8twin src/ms2130s src/ms2131s
	$(PYTHON) tools/verify_docs.py --hygiene

verify-ms2131:
	tools/s8link --target ms2131 --jobs $(JOBS)
	tools/s8image --target ms2131

verify-lib2027:
	tools/s8link --target lib2027 --jobs $(JOBS)
	tools/s8image --target lib2027

verify-b31s:
	tools/s8modcheck --target b31s
	tools/s8place b31s --check
	tools/s8image --roundtrip roms/b31s.bin

verify-b30s:
	tools/s8modcheck --target b30s
	tools/s8place b30s --check
	tools/s8image --roundtrip roms/b30s.bin

verify-z6:
	tools/s8modcheck --target z6
	tools/s8place z6 --check
	tools/s8image --roundtrip roms/z6.bin

verify-gate:
	tools/verify-gate

clean:
	$(PYTHON) -c "import shutil; [shutil.rmtree(p, ignore_errors=True) for p in ('build', 'assets')]"
