.PHONY: all compile run deneyler tsan clean

all: compile

# proje c ile yazıldığı için g++ yerine gcc var
compile:
	mkdir -p bin logs
	gcc -Wall -Wextra -O2 -pthread -I ./src -I ./src/common src/*.c src/common/*.c -o bin/osproje

run: compile
	./bin/osproje configs/ornek.cfg

# beş deney aynı anda çalışır toplam 1 dakika sürer
deneyler: compile
	mkdir -p ciktilar
	./bin/osproje -s configs/deney1.cfg > ciktilar/deney1.txt & \
	./bin/osproje -s configs/deney2.cfg > ciktilar/deney2.txt & \
	./bin/osproje -s configs/deney3.cfg > ciktilar/deney3.txt & \
	./bin/osproje -s configs/deney4.cfg > ciktilar/deney4.txt & \
	./bin/osproje -s configs/deney5.cfg > ciktilar/deney5.txt & \
	wait

# yarış durumu var mı diye bakmak için
tsan:
	mkdir -p bin logs
	gcc -Wall -Wextra -g -fsanitize=thread -pthread -I ./src -I ./src/common src/*.c src/common/*.c -o bin/osproje_tsan

clean:
	rm -rf bin logs
