CC ?= cc
NODE ?= node
PROFILE ?= optimized
ifeq ($(PROFILE),reference)
OPT = -O2
else ifeq ($(PROFILE),optimized)
OPT = -O3 -flto
else
$(error PROFILE must be reference or optimized)
endif
DSP_FLAGS = -std=c11 -Wall -Wextra -Wpedantic -ffp-contract=off $(OPT)
BUILD = build/$(PROFILE)
CORE = src/dsp/vocoder.c
HEADER = src/dsp/vocoder.h
SYNTH = src/dsp/carrier_synth.c src/dsp/carrier_presets.c src/dsp/carrier_performance.c
SYNTH_HEADERS = src/dsp/carrier_synth.h src/dsp/carrier_performance.h

.PHONY: all test parity benchmark
all: $(BUILD)/render $(BUILD)/benchmark $(BUILD)/filters $(BUILD)/envelopes $(BUILD)/m2_measure $(BUILD)/m3_synth $(BUILD)/m3_benchmark

$(BUILD):
	mkdir -p $@

$(BUILD)/%: tools/%.c $(CORE) $(HEADER) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DSP_FLAGS) -Isrc/dsp $< $(CORE) $(LDFLAGS) -lm -o $@

$(BUILD)/original_test: src/dsp/vocoder_test.c $(CORE) $(HEADER) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DSP_FLAGS) $< $(CORE) $(LDFLAGS) -lm -o $@

$(BUILD)/m3_synth $(BUILD)/m3_test $(BUILD)/m3_benchmark: $(BUILD)/%: tools/%.c $(CORE) $(HEADER) $(SYNTH) $(SYNTH_HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DSP_FLAGS) -Isrc/dsp $< $(CORE) $(SYNTH) $(LDFLAGS) -lm -o $@

test: $(BUILD)/original_test $(BUILD)/m1_test $(BUILD)/m2_test $(BUILD)/m3_test
	$(BUILD)/original_test
	$(BUILD)/m1_test
	$(BUILD)/m2_test
	$(BUILD)/m3_test

parity: $(BUILD)/m1_test $(BUILD)/m2_test $(BUILD)/m3_test
	for rate in 32000 44100 48000 96000; do $(BUILD)/m1_test $$rate > $(BUILD)/parity-$$rate.f32 || exit; done
	"$(NODE)" tools/parity.cjs $(BUILD)
	for rate in 32000 44100 48000 96000; do $(BUILD)/m2_test $$rate > $(BUILD)/m2-parity-$$rate.f32 || exit; done
	"$(NODE)" tools/m2_parity.cjs $(BUILD)
	for rate in 32000 44100 48000 96000; do $(BUILD)/m3_test $$rate > $(BUILD)/m3-parity-$$rate.f32 || exit; done
	"$(NODE)" tools/m3_parity.cjs $(BUILD)

benchmark: $(BUILD)/benchmark
	$(BUILD)/benchmark
