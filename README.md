# tarsau

Bu proje, tar benzeri çalışan ancak sıkıştırma yapmayan bir arşivleme aracıdır. C diliyle, POSIX uyumlu Linux/Unix ortamı için geliştirilmiştir.

## Özellikler

- `-b` ile en fazla 32 metin dosyasını tek bir `.sau` arşivine birleştirir.
- `-o` verilmezse varsayılan çıktı adı `a.sau` olur.
- `-a` ile `.sau` arşivini açar ve dosya izinlerini koruyarak çıkarır.
- Çıkış dizini yoksa otomatik oluşturur.
- Türkçe hata mesajları üretir.

## Derleme

```bash
make
```

## Kullanım

```bash
./tarsau -b t1.txt t2.txt -o arsiv.sau
./tarsau -a arsiv.sau cikti_dizini
./tarsau -a arsiv.sau
```

## Arşiv Formatı

Arşiv iki bölümden oluşur:

1. İlk 10 bayt, organizasyon bölümünün ASCII uzunluğunu tutar.
2. Organizasyon bölümünde kayıtlar `|dosya_adi,izinler,boyut|` biçiminde tutulur.
3. Kayıtların ardından dosya içerikleri ardışık şekilde yazılır.

## Rapor Notu

`report/rapor.md` dosyası proje raporu için başlangıç şablonudur.