.PHONY: all compile run deneyler tsan clean

SRCS    := $(wildcard src/*.c src/common/*.c)
HEADERS := $(wildcard src/*.h src/common/*.h)

ifeq ($(origin CC),default)
    CC := gcc
endif

ifeq ($(OS),Windows_NT)
    EXE := .exe
    TARGET := bin/osproje$(EXE)
    RUN_TARGET := bin\osproje$(EXE)
    WIN_CMD := $(filter Windows_NT,$(shell echo %OS%))

    ifeq ($(basename $(notdir $(CC))),cl)
        COMPILE_CMD = $(CC) /nologo /W3 /O2 /std:c11 /experimental:c11atomics /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0601 -I src -I src/common $(SRCS) /Fe:$(TARGET) /Fo:bin/
    else
        COMPILE_CMD = $(CC) -Wall -Wextra -O2 -D_WIN32_WINNT=0x0601 -I ./src -I ./src/common $(SRCS) -o $(TARGET)
    endif
else
    EXE :=
    TARGET := bin/osproje
    RUN_TARGET := ./$(TARGET)
    WIN_CMD :=
    COMPILE_CMD = $(CC) -Wall -Wextra -O2 -pthread -I ./src -I ./src/common $(SRCS) -o $(TARGET)
endif

all: compile

compile: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
ifeq ($(WIN_CMD),Windows_NT)
	@if not exist bin mkdir bin
	@if not exist logs mkdir logs
else
	mkdir -p bin logs
endif
	$(COMPILE_CMD)

run: compile
ifeq ($(WIN_CMD),Windows_NT)
	$(RUN_TARGET) configs/ornek.cfg
else
	./$(TARGET) configs/ornek.cfg
endif

# beş deney aynı anda çalışır toplam 1 dakika sürer
deneyler: compile
ifeq ($(WIN_CMD),Windows_NT)
	@if not exist ciktilar mkdir ciktilar
	powershell -NoProfile -Command "$$p = 1..5 | ForEach-Object { Start-Process -FilePath '$(RUN_TARGET)' -ArgumentList '-s', ('configs/deney' + $$_ + '.cfg') -RedirectStandardOutput ('ciktilar/deney' + $$_ + '.txt') -NoNewWindow -PassThru }; $$p | Wait-Process"
else
	mkdir -p ciktilar
	./$(TARGET) -s configs/deney1.cfg > ciktilar/deney1.txt & \
	./$(TARGET) -s configs/deney2.cfg > ciktilar/deney2.txt & \
	./$(TARGET) -s configs/deney3.cfg > ciktilar/deney3.txt & \
	./$(TARGET) -s configs/deney4.cfg > ciktilar/deney4.txt & \
	./$(TARGET) -s configs/deney5.cfg > ciktilar/deney5.txt & \
	wait
endif

# yarış durumu var mı diye bakmak için
tsan:
ifeq ($(OS),Windows_NT)
	@echo ThreadSanitizer sadece Linux veya WSL uzerinde desteklenir.
else
	mkdir -p bin logs
	$(CC) -Wall -Wextra -g -fsanitize=thread -pthread -I ./src -I ./src/common $(SRCS) -o bin/osproje_tsan
endif

clean:
ifeq ($(WIN_CMD),Windows_NT)
	@if exist bin rmdir /s /q bin
	@if exist logs rmdir /s /q logs
else
	rm -rf bin logs
endif
