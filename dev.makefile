# This is only for jsoncpp developers/contributors.
# We use this to sign releases, generate documentation, etc.
VER?=$(shell cat version.txt)
PYTHON?=python3

default:
	@echo "VER=${VER}"
sign: jsoncpp-${VER}.tar.gz
	gpg --armor --detach-sign $<
	gpg --verify $<.asc
	# Then upload .asc to the release.
jsoncpp-%.tar.gz:
	curl https://github.com/open-source-parsers/jsoncpp/archive/$*.tar.gz -o $@
dox:
	python doxybuild.py --doxygen=$$(which doxygen) --in doc/web_doxyfile.in
	rsync -va -c --delete dist/doxygen/jsoncpp-api-html-${VER}/ ../jsoncpp-docs/doxygen/
	# Then 'git add -A' and 'git push' in jsoncpp-docs.
build:
	mkdir -p build/debug
	cd build/debug; cmake -DCMAKE_BUILD_TYPE=debug -DBUILD_SHARED_LIBS=ON -G "Unix Makefiles" ../..
	make -C build/debug

# dist/ and src-flat/ are generated from src/lib_json + include/json, so both
# are rebuilt here before compiling them; _copies_check.py then verifies that
# the generated trees still match the source copy.
test-amalgamate:
	$(PYTHON) gen_copies.py
	cd dist && gcc -I. -c jsoncpp.cpp
	cd src-flat/json && gcc -I. -c json_reader.cpp json_value.cpp json_writer.cpp
	$(PYTHON) -I _copies_check.py

valgrind:
	valgrind --error-exitcode=42 --leak-check=full ./build/debug/src/test_lib_json/jsoncpp_test

clean:
	\rm -rf *.gz *.asc dist/ src-flat/

.PHONY: build
