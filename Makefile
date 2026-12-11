.DEFAULT_GOAL := all

SRC := bsynth/src
LEAF := $(SRC)/leaf
LEAF_BUILD := $(abspath build/leaf)
LEAF_LIB := $(LEAF_BUILD)/libleaf.a

CPPFLAGS += -I$(SRC) -I$(LEAF)/Inc -I$(LEAF)/Externals
CFLAGS ?= -O2 -g
APP_OBJECTS := build/sineSynthesizer.o build/midiThread.o build/midiQueue.o build/sineSynth.o
VOICE_TEST_OBJECTS := build/test_voice_recovery.o build/sineSynth.o
QUEUE_TEST_OBJECTS := build/test_midi_queue.o build/midiQueue.o

.PHONY: all test clean FORCE
all: build/sineSynthesizer

test: build/test_voice_recovery build/test_midi_queue
	./build/test_voice_recovery
	./build/test_midi_queue

build/sineSynthesizer: $(APP_OBJECTS) $(LEAF_LIB)
	$(CC) $(LDFLAGS) -o $@ $^ -lportaudio -lasound -pthread -lm $(LDLIBS)

build/test_voice_recovery: $(VOICE_TEST_OBJECTS) $(LEAF_LIB)
	$(CC) $(LDFLAGS) -o $@ $^ -lm $(LDLIBS)

build/test_midi_queue: $(QUEUE_TEST_OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/sineSynthesizer.o build/midiThread.o: CFLAGS += -pthread

build/%.o: $(SRC)/%.c Makefile | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -MMD -MP -c $< -o $@

build/test_%.o: tests/test_%.c Makefile | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -MMD -MP -c $< -o $@

$(LEAF_LIB): FORCE
	$(MAKE) -C $(LEAF) BUILD_DIR=$(LEAF_BUILD) CC="$(CC)" AR="$(AR)"

build:
	mkdir -p $@

clean:
	$(RM) -r build

-include $(APP_OBJECTS:.o=.d) $(VOICE_TEST_OBJECTS:.o=.d) $(QUEUE_TEST_OBJECTS:.o=.d)
