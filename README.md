# Deprem Lab

3B inşaat sandbox'ı + deprem dayanıklılık simülasyonu. Fizik **kafes (XPBD) modeli**; kırılma rastgele, sıra-bağımlı ve yorulmalı; deprem **Sismik Ajan** tarafından üretilir. Bina ya da bir **şehir** kur, insan sayısını kat kat ayarla, Mw 4.5–8.5 arası dayanıklılık testi koştur.

<img width="1402" height="858" alt="image" src="https://github.com/user-attachments/assets/c0fd82dc-d873-47fb-b367-b9bbb2bd54f9" />


- **8 kat sınırı kalktı**: 30×30 hücre × **30 kat** 20 katlı kule şablonu var.
- **Her kata insan sayısı**: `İnsan` aracı; oda başına ayarla, **Üçgen** ile o katın bağlı tüm odalarına uygula. Sağ panel seçili binanın kat başına insanını gösterir. İnsanlar yapıya 75 kg/kişi yük ekler ve deprem sonrası **tahmini ölü/yaralı** hesaplanır.
- **Şehir**: Menü → Şehir kur (3×3 / 4×4 / 5×5 parsel; karma eski şehir: çerçeve, perdeli, çelik, ahşap, tuğla, yumuşak kat). Bina başına durum listesi, şehir geneli çöken/hasarlı bina ve can kaybı.
- **10 malzeme**: Ahşap, Betonarme C25, Çelik S275, Tuğla, CLT, Yüksek dayanımlı beton C50, Çelik S355, Taş (kâgir), Bambu, Hafif çelik (LSF) + tahmini maliyet.
- **Zemin sınıfı** (ZA–ZD): genlik ve baskın frekans değişir (yumuşak zeminde uzun periyot, yüksek binayı zorlar).
- **DualShock 4 öncelikli** kontrol; tüm işlevler kumandayla erişilebilir (konsolda klavye yok).
- **PS4**

## Yapı
```
src/sim.c/.h        fizik, şehir, insanlar, deprem, test  (saf C99; platform yok)
src/ui.c            oyun/arayüz (yalnızca pal.h)
src/pal.h           platform arayüzü
src/soft.c, font_data.h   yazılım 3B render + Türkçe bitmap font (GPU gerekmez)
src/pal_sdl.c       SDL2 arka ucu  → masaüstü + OpenOrbis PS4 (.pkg)
src/pal_raylib.c    raylib arka ucu → masaüstü + raylib4PlayStation (orbisdev)
src/pal_ppm.c       ekransız test arka ucu
tools/              sim_test, ui_test, gen_font.py
ps4/                PS4 derleme dosyaları ve kılavuz
```

## Derleme
```
make test            # çekirdek + arayüz testleri (SDL/raylib gerekmez)
make san             # aynısı ASan+UBSan ile
make sdl             # libsdl2-dev gerekir
make raylib          # raylib >= 5.0 gerekir
```
(Çalıştırılabilir dosya yazamayan bir dizindeyse: `make test BUILD=/tmp/dlbuild`.)

## PC'de klavye/fare eşlemesi (kumanda yoksa)
Oklar = D-pad · Enter/Space = Çarpı · Backspace/Del = Kare · Tab/M = Üçgen · B/N = Daire · Q/E = L1/R1 · S/W (ya da PgDn/PgUp) = L2/R2 · Z/X = L3/R3 (yakınlaş/uzaklaş) · Esc/F1 = Options (menü) · P = Touchpad (inşaat ⇄ simülasyon) · A/D, R/F = kamera döndür · I/J/K/L = kamera kaydır.
Fare: hareket = imleç, sol tık = koy, sağ tık sürükle = kamera, tekerlek = yakınlık.

## Doğrulanan / doğrulanmayan
Doğrulanan (bu ortamda): çekirdek (ASan/UBSan, şehir performansı), arayüz (sentetik girdi + ekran görüntüleri), yazılım render.
**Doğrulanmayan:** SDL/raylib arka uçları gerçek kütüphanelerle çalıştırılmadı (yalnızca sahte başlıkla derleme), **hiçbir şey PS4'te denenmedi ve `.pkg` derlenmedi** (ayrıntı: `ps4/README_PS4.md`).

## Ölçülenler (masaüstü, tek çekirdek)
- 20 katlı kule, 7.7 bin eleman: ~3.5 ms/adım (60 Hz bütçesi 16.7 ms).
- 25 bin elemanlı büyük şehir: ~10 ms/adım. Eleman çoğaldıkça alt adım sayısı otomatik düşer (6–16) ve gerekirse zaman yavaşlar. Deprem bitince yapı yerleşir ve simülasyon **uykuya** geçer.
- PS4'teki hız **ölçülmedi**; Jaguar çekirdekleri masaüstünden çok yavaş olduğu için küçük şehirle başla, Menü → Fizik kalitesi'ni düşür.

## Modelin sınırları (bilerek açık yazıyorum)
- Mw eşikleri **göreli/niteliksel**: parametreler "mantıklı sıralama" verecek şekilde ayarlandı (soft-story < çıplak çerçeve < perdeli/çaprazlı), mühendislik tahmini değildir. Karma eski şehir bilerek zayıf yapılarla dolu olduğu için Mw 7'de çok bina çöker.
- Can kaybı oranları (oda çöktüğünde ölüm %30, yaralı %35 vb.) **kaba varsayımlardır**, HAZUS tarzı gerçek bir model değil. `sim.c` içindeki `CAS[][]` tablosundan değiştirilir.
- Tüm şehir **tek ve aynı yer hareketini** alır (dalga yayılımı, bina–bina çarpışması, zemin sıvılaşması yok).
- Enkaz: nokta kütle + çubuk; dönen sert cisim değil. Yığınlar temas çözücüde titreşebildiği için yerleşme fazı 10 sn sürünce simülasyon uykuya alınır (bilinen kusur, kökten çözülmedi).
- Kafes modelinde eğilme "diz" kısıtlarıyla taklit edilir; gerçek FEM değildir.
