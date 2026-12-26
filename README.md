# Üretici – Tüketici ve Kilitlenme Tespit Sistemi

Sakarya Üniversitesi, 2026 – 2027 Güz, İşletim Sistemleri dersi projesi.

Ayar dosyasında tanımlanan üretici ve tüketici iş parçacıkları sınırlı tamponlar üzerinden veri aktarır. Arka planda çalışan bir dedektör kilitlenmeleri bulur, ekrana basar ve çözer.

## Derleme ve çalıştırma

Linux / WSL (`gcc` + `make`), macOS (Xcode komut satırı araçları) veya Windows (MinGW `gcc` + `mingw32-make` / GNU `make`, ya da MSVC `CC=cl`) üzerinde ek bir kütüphane gerekmeden doğrudan derlenir.

```
make                                   # Linux/WSL/macOS: bin/osproje oluşur
mingw32-make                           # Windows (MinGW): bin/osproje.exe oluşur
make run                               # ödevdeki örnek ayarla çalıştırır (20 sn)
./bin/osproje configs/deney3.cfg       # istenen ayarla çalıştırır (Windows: bin\osproje.exe)
./bin/osproje -s configs/deney3.cfg    # terminale sadece önemli olayları basar
make deneyler                          # 5 deneyi aynı anda çalıştırır (60 sn)
make tsan                              # yarış durumu kontrolü için ThreadSanitizer sürümü (Linux/WSL)
make clean
```

Her çalıştırmanın ayrıntılı logu `logs/` klasörüne, deneylerin terminal çıktısı `ciktilar/` klasörüne yazılır.

## Ayar dosyası

```
A[22]      // A tamponunun boyutu
t:20       // çalışma süresi (sn)
P1>A       // P1, A'ya üretir
A>C1       // C1, A'dan tüketir
B>C3>A     // C3, B'den tüketir ve A'ya üretir
P1:2       // P1 her 2 ms'de bir üretir
d:1        // isteğe bağlı: aktarıcılar iki tamponun kilidini birden tutar
```

`d` ayarı bize aittir ve Deney 3'te kilitlenmeyi bilerek oluşturmak için kullanılır. Yazılmazsa kapalıdır.

## Dosyalar

| Dosya | Görevi |
|---|---|
| `src/main.c` | Başlatma, süre takibi, kapanış |
| `src/producer.c` | Üretici iş parçacığı |
| `src/consumer.c` | Tüketici ve aktarıcı iş parçacıkları |
| `src/buffer.c` | Sınırlı tampon |
| `src/sync.c` | Kilit alma, bırakma ve koşullu bekleme |
| `src/deadlock.c` | Kilitlenme dedektörü |
| `src/config.c` | Ayar dosyası ayrıştırıcısı |
| `src/logger.c` | Loglama |
| `src/stats.c` | Ölçümler ve doğruluk kontrolü |
| `src/common/` | Ortak tipler, zaman ve uyku fonksiyonları |
| `configs/` | Örnek ayar, 5 deney ve iki ek deneme |
| `ciktilar/` | Çalışan uygulamanın terminal çıktıları (`ornek.txt` kısaltılmıştır) |
| `docs/REPORT.pdf` | Teknik rapor |
