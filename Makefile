CC      ?= gcc
CFLAGS  ?= -O3 -march=x86-64-v3 -ffast-math -Wall -Wextra
PKGS     = gtk+-3.0 libpulse-simple libpulse epoxy

johnnys-shooter: main.c gpu.c shaders.glsl models/models.bin models/labels.png models/nature.bin models/leaves.png
	$(CC) $(CFLAGS) -fopenmp main.c -o $@ $$(pkg-config --cflags --libs $(PKGS)) -lm

run: johnnys-shooter
	./johnnys-shooter

test: johnnys-shooter
	@r=0; ps=; for t in basis ton ki0 ki1 ki2 karte1 karte2 karte3 netz netzbombe netzgruppen ausfall bots0 bots1 bots2 bots3; do ./johnnys-shooter --selftest . $$t & ps="$$ps $$!"; done; \
	for p in $$ps; do wait $$p || r=1; done; exit $$r
	@./johnnys-shooter --selftest . karten && ./johnnys-shooter --selftest . tempo && ./johnnys-shooter --selftest . gpu

clean:
	rm -f johnnys-shooter test_*.png test_*.ini

# Modelle neu aus Blender erzeugen (nach Änderungen an build_models.py)
models:
	blender --background --python-exit-code 1 --python models/build_models.py
	blender --background --python-exit-code 1 --python models/build_nature.py
	python3 models/clean_blend.py

# Schriftzüge neu malen (nach Änderungen an build_labels.py)
labels:
	python3 models/build_labels.py
	python3 models/build_leaves.py

.PHONY: models labels run test clean
