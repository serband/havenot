CRYPTO ?= 1
BUILD ?= build/crypto-$(CRYPTO)
RS := vendor/readstat/src
CPPFLAGS += -I$(RS) -Inative -DHAVE_SAS7BDAT_CRYPTO=$(CRYPTO)
CFLAGS ?= -O2 -g
CFLAGS += -std=gnu11 -Wall -Wextra -fPIC -MMD -MP
ifeq ($(shell uname -s),Darwin)
LDLIBS += -liconv
OPENSSL_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/openssl@3 /usr/local/opt/openssl@3))
endif
ifeq ($(CRYPTO),1)
ifneq ($(OPENSSL_PREFIX),)
CPPFLAGS += -I$(OPENSSL_PREFIX)/include
LDFLAGS += -L$(OPENSSL_PREFIX)/lib
endif
LDLIBS += -lcrypto
endif

SOURCES := $(wildcard $(RS)/*.c $(RS)/sas/*.c native/*.c)
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES))
TEST := $(BUILD)/tests/native.o

.PHONY: all test
all: $(BUILD)/check

$(BUILD)/$(RS)/%.o: CFLAGS += -fvisibility=hidden -Wno-unused-parameter -Wno-sign-compare
$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/check: $(TEST) $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(BUILD)/check
	@mkdir -p $(BUILD)/runs
	@dir=$$(mktemp -d $(BUILD)/runs/run.XXXXXXXX) && $(BUILD)/check "$$dir"

-include $(OBJECTS:.o=.d) $(TEST:.o=.d)

PYTHON ?= python3
.PHONY: python r check-python check-r
python: $(BUILD)/libhavenot.so
R_LIBRARY := $(abspath $(BUILD)/r-library)
R_ARCHIVE := $(BUILD)/havenot_$(shell awk '/^Version:/ {print $$2}' bindings/r/DESCRIPTION).tar.gz
R_INPUTS := NOTICE licenses/OpenSSL.txt $(wildcard bindings/r/* bindings/r/man/* bindings/r/tests/* native/*.[ch] \
    $(RS)/*.[ch] $(RS)/sas/*.[ch] tests/fixtures/sample_aes*.sas7bdat) vendor/readstat/LICENSE

.PHONY: r-source
r-source: $(R_ARCHIVE)

$(R_ARCHIVE): $(R_INPUTS)
	sh bindings/r/assemble.sh "$(BUILD)"

r: $(R_ARCHIVE)
	@mkdir -p "$(R_LIBRARY)"
	CRYPTO=$(CRYPTO) OPENSSL_PREFIX="$(OPENSSL_PREFIX)" R CMD INSTALL -l "$(R_LIBRARY)" "$<"

$(BUILD)/libhavenot.so: $(OBJECTS)
	$(CC) -shared $(LDFLAGS) $^ $(LDLIBS) -o $@

check-python: python $(BUILD)/check
	@mkdir -p $(BUILD)/runs
	@dir=$$(mktemp -d $(BUILD)/runs/py.XXXXXXXX) && $(BUILD)/check "$$dir" && \
	HAVENOT_LIB=$(abspath $(BUILD)/libhavenot.so) PYTHONPATH=bindings/python $(PYTHON) tests/reader.py "$$dir" $(CRYPTO)

check-r: r $(BUILD)/check
	@mkdir -p $(BUILD)/runs
	@dir=$$(mktemp -d $(BUILD)/runs/r.XXXXXXXX) && $(BUILD)/check "$$dir" && \
	R_LIBS="$(R_LIBRARY)" Rscript --vanilla tests/reader.R "$$dir" $(CRYPTO) && \
	R_LIBS="$(R_LIBRARY)" Rscript --vanilla tests/coexist.R "$$dir" && \
	HN_FIRST=1 R_LIBS="$(R_LIBRARY)" Rscript --vanilla tests/coexist.R "$$dir" && \
	(cd tests/fixtures && CRYPTO=$(CRYPTO) R_LIBS="$(R_LIBRARY)" Rscript --vanilla ../../bindings/r/tests/roundtrip.R)
