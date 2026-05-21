# Sistem Programlama Projesi Raporu
## Bilgisayar Mühendisliği — 2025-2026 Bahar Dönemi

**Öğrenci Numaraları:** b211210095 / b211210024  
**Teslim Tarihi:** 24 Mayıs 2026  
**GitHub Adresi:** https://github.com/[KULLANICI_ADI]/tarsau *(güncellenecek)*

---

## 1. Proje Tanımı

Bu projede, `tar`, `rar` veya `zip` gibi çalışan ancak sıkıştırma yapmayan **tarsau** adlı bir arşivleme programı geliştirilmiştir. Program, Linux/Unix ortamında C dilinde yazılmış olup POSIX standartlarına uygundur.

Program iki temel işlev sunar:
- **`-b` modu:** Birden fazla ASCII metin dosyasını tek bir `.sau` arşiv dosyasında birleştirir.
- **`-a` modu:** Bir `.sau` arşiv dosyasını belirtilen dizine açar, orijinal dosya izinlerini korur.

---

## 2. Proje Mimarisi

### 2.1 Dosya Yapısı

```
tarsau/
├── Makefile
├── include/
│   └── tarsau.h         ← veri yapıları ve fonksiyon bildirimleri
├── src/
│   ├── main.c           ← giriş noktası
│   ├── cli.c            ← komut satırı ayrıştırma ve mod yönetimi
│   ├── files.c          ← dosya okuma, metin doğrulama, dizin işlemleri
│   └── archive.c        ← .sau arşiv oluşturma ve açma mantığı
├── report/
│   └── rapor.md
├── sample1.txt
├── sample2.txt
└── test.sau
```

### 2.2 Veri Yapıları (`include/tarsau.h`)

```c
#define TARSAU_MAX_INPUT_FILES 32
#define TARSAU_MAX_ARCHIVE_SIZE (200ULL * 1024ULL * 1024ULL)  // 200 MB

typedef struct {
    char *name;          // dosya adı (basename)
    char *path;          // tam yol
    size_t size;         // bayt cinsinden boyut
    mode_t mode;         // POSIX izin bitleri (örn. 0644)
    unsigned char *data; // dosya içeriği
} TarSauInputFile;
```

---

## 3. Arşiv Dosyası (.sau) Formatı

Arşiv dosyası iki bölümden oluşur:

```
[10 bayt: organizasyon boyutu][organizasyon bölümü][dosya içerikleri]
```

**Örnek:**
```
0000000038|sample1.txt,644,7||sample2.txt,644,7|hello
world
```

- İlk 10 bayt: `0000000038` → organizasyon bölümünün uzunluğu (38 bayt)
- Her kayıt: `|dosyaadi,izinler,boyut|` biçiminde, `|` ile ayrılır
- İzinler: sekizlik (octal) formatta 3 basamaklı (örn. `644`)
- Ardından dosya içerikleri herhangi bir ayraç olmaksızın art arda yazılır

### 3.1 Arşiv Oluşturma Kodu (`src/archive.c`)

```c
int tarsau_build_archive(const char *archive_path,
                         TarSauInputFile *files,
                         size_t file_count) {
    // Önce organizasyon bölümünün toplam boyutunu hesapla
    size_t section_size = 0;
    for (size_t i = 0; i < file_count; ++i) {
        int record_len = snprintf(NULL, 0,
                                  "|%s,%03o,%lu|",
                                  files[i].name,
                                  (unsigned int)(files[i].mode & 0777),
                                  (unsigned long)files[i].size);
        section_size += (size_t)record_len;
    }

    // İlk 10 bayta boyutu yaz, ardından kayıtları, ardından dosya verilerini yaz
    char size_prefix[11];
    snprintf(size_prefix, sizeof(size_prefix), "%010lu",
             (unsigned long)section_size);
    // ... (kayıt yazma ve dosya içeriği yazma devam eder)
}
```

### 3.2 Arşiv Açma Kodu (`src/archive.c`)

```c
int tarsau_extract_archive(const char *archive_path,
                           const char *output_dir) {
    // 10 bayt boyut oku → organizasyon bölümünü oku → parse et
    // Her kayıt için: dosya oluştur, içeriği yaz, chmod() ile izinleri uygula
}
```

---

## 4. Temel Fonksiyonlar

### 4.1 Metin Dosyası Doğrulama (`src/files.c`)

Program yalnızca ASCII metin dosyalarını kabul eder. Tüm baytların `0x7F` değerinin altında olması kontrol edilir:

```c
bool tarsau_is_text_file(const unsigned char *buffer, size_t size) {
    for (size_t i = 0; i < size; ++i) {
        if (buffer[i] > 0x7F) {
            return false;
        }
    }
    return true;
}
```

### 4.2 Dizin Oluşturma (`src/files.c`)

Çıkış dizini yoksa özyinelemeli olarak oluşturulur (`mkdir -p` davranışı):

```c
int tarsau_mkdir_p(const char *path, mode_t mode) {
    // yolu karakter karakter tarar, '/' gördüğünde ara dizini oluşturur
    // errno == EEXIST ise zaten var demektir, hata sayılmaz
}
```

### 4.3 Komut Satırı Ayrıştırma (`src/cli.c`)

```c
int tarsau_run(int argc, char **argv) {
    if (strcmp(argv[1], "-b") == 0) return run_build_mode(argc, argv);
    if (strcmp(argv[1], "-a") == 0) return run_extract_mode(argc, argv);
    tarsau_print_usage();
    return 1;
}
```

---

## 5. Hata Kontrolleri

| Durum | Çıktı |
|---|---|
| Uyumsuz giriş dosyası (binary vb.) | `t7 giriş dosyasının formatı uyumsuzdur!` |
| `.sau` uzantısız arşiv adı | `Arşiv dosyası uygunsuz veya bozuk!` |
| Bozuk/geçersiz arşiv dosyası | `Arşiv dosyası uygunsuz veya bozuk!` |
| 32'den fazla giriş dosyası | `En fazla 32 giriş dosyası kabul edilir!` |
| Toplam boyut 200 MB aşımı | `Giriş dosyalarının toplam boyutu 200 MB'ı geçemez!` |
| Yetersiz bellek | `Bellek ayrılması başarısız oldu!` |

---

## 6. Derleme

```bash
make
```

Makefile içeriği:

```makefile
CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude

SRC = src/main.c src/cli.c src/files.c src/archive.c
OBJ = $(SRC:.c=.o)
TARGET = tarsau

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

%.o: %.c include/tarsau.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)
```

---

## 7. Test Senaryoları ve Ekran Çıktıları

### 7.1 Arşiv Oluşturma (`-b` modu)

**Komut:**
```bash
./tarsau -b sample1.txt sample2.txt -o arsiv.sau
```

**Beklenen çıktı:**
```
Dosyalar birleştirildi.
```

*[EKRAN GÖRÜNTÜSÜ: derleme ve -b komutu çalıştırması buraya eklenecek]*

---

### 7.2 Arşivi Açma (`-a` modu)

**Komut:**
```bash
./tarsau -a arsiv.sau cikti
```

**Beklenen çıktı:**
```
cikti dizininde sample1.txt ve sample2.txt dosyaları açıldı.
```

*[EKRAN GÖRÜNTÜSÜ: -a komutu ve ls cikti/ çıktısı buraya eklenecek]*

---

### 7.3 Varsayılan Arşiv Adı (`a.sau`)

**Komut:**
```bash
./tarsau -b sample1.txt sample2.txt
```

**Beklenen çıktı:**
```
Dosyalar birleştirildi.
```

```bash
ls -la a.sau
```

*[EKRAN GÖRÜNTÜSÜ buraya eklenecek]*

---

### 7.4 Hatalı Dosya Formatı

**Komut (binary dosya ile):**
```bash
./tarsau -b tarsau -o test.sau
```

**Beklenen çıktı:**
```
tarsau giriş dosyasının formatı uyumsuzdur!
```

*[EKRAN GÖRÜNTÜSÜ buraya eklenecek]*

---

### 7.5 Bozuk/Geçersiz Arşiv

**Komut:**
```bash
./tarsau -a sample1.txt cikti
```

**Beklenen çıktı:**
```
Arşiv dosyası uygunsuz veya bozuk!
```

*[EKRAN GÖRÜNTÜSÜ buraya eklenecek]*

---

### 7.6 Dosya İzinlerinin Korunması

```bash
chmod 755 sample1.txt
./tarsau -b sample1.txt -o perm_test.sau
./tarsau -a perm_test.sau cikti2
ls -la cikti2/
```

**Beklenen:** `cikti2/sample1.txt` dosyasının izni `rwxr-xr-x` (755) olmalıdır.

*[EKRAN GÖRÜNTÜSÜ buraya eklenecek]*

---

## 8. Sonuç

`tarsau` projesi, POSIX uyumlu C dilinde modüler bir yapıda geliştirilmiştir. Program;
- Metin dosyalarını birleştirerek özel formatta `.sau` arşivi oluşturabilmekte,
- Arşivi açarken dosya izinlerini orijinal haliyle koruyabilmekte,
- Tüm hata durumlarında açıklayıcı mesajlar vererek temiz bir çıkış yapmaktadır.

Kod `gcc -std=c11 -Wall -Wextra -Wpedantic -Werror` bayraklarıyla uyarısız derlenmekte, `make` komutuyla tek adımda inşa edilmektedir.
