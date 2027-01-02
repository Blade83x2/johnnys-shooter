CC      ?= gcc
CFLAGS  ?= -O3 -march=x86-64-v3 -ffast-math -Wall -Wextra
PKGS     = gtk+-3.0 libpulse-simple libpulse epoxy

# Jeder erfolgreiche Bau erhöht die letzte Zahl in version.txt. Die vorderen beiden änderst du dort von Hand.
johnnys-shooter: main.c gpu.c shaders.glsl models/models.bin models/labels.png models/nature.bin models/leaves.png
	@v=$$(awk -F. 'NR == 1 { print $$1 "." $$2 "." $$3 + 1 }' version.txt) && echo "Version $$v" && set -x && \
	$(CC) $(CFLAGS) -DVERSION="\"$$v\"" -fopenmp main.c -o $@ $$(pkg-config --cflags --libs $(PKGS)) -lm && echo "$$v" > version.txt

run: johnnys-shooter
	./johnnys-shooter

test: johnnys-shooter
	@r=0; ps=; for t in basis ton ki0 ki1 ki2 karte1 karte2 karte3 netz netzbombe netzgruppen ausfall bots0 bots1 bots2 bots3 einschuss; do ./johnnys-shooter --selftest . $$t & ps="$$ps $$!"; done; \
	for p in $$ps; do wait $$p || r=1; done; exit $$r
	@./johnnys-shooter --selftest . karten && ./johnnys-shooter --selftest . tempo && ./johnnys-shooter --selftest . gpu

clean:
	rm -f johnnys-shooter test_*.png test_*.ini

# Bilder der README neu aufnehmen (braucht OpenGL 3.3 und python3-pil)
bilder: johnnys-shooter
	@d=$$(mktemp -d) && ./johnnys-shooter --selftest $$d bilder && python3 -c "import sys; from PIL import Image; [Image.open(sys.argv[1] + '/test_' + n + '.png').convert('RGB').save('docs/' + n + '.jpg', quality=90) for n in 'auswahl kampf wueste berge insel teams einstellungen'.split()]" $$d; r=$$?; rm -rf "$$d"; exit $$r

# Bilder und Tabellen in models/README.md neu erzeugen (braucht python3-pil)
modellbilder: johnnys-shooter
	@d=$$(mktemp -d) && ./johnnys-shooter --selftest $$d modellbilder > $$d/liste.tsv && python3 models/build_docs.py $$d; r=$$?; rm -rf "$$d"; exit $$r

# Modelle neu aus Blender erzeugen (nach Änderungen an build_models.py)
models:
	blender --background --python-exit-code 1 --python models/build_models.py
	blender --background --python-exit-code 1 --python models/build_nature.py
	python3 models/clean_blend.py

# Freds Schriftzüge und die Blätter neu malen (nach Änderungen an build_labels.py oder build_leaves.py)
labels:
	python3 models/build_labels.py
	python3 models/build_leaves.py

.PHONY: bilder modellbilder models labels run test clean
