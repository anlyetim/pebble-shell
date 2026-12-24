<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell Uygulaması

**Pebble Shell'in bağımsız Windows uygulaması. Windhawk gerekmez.**

[English](README.md) · **Türkçe** · [Pebble Shell'e dön](../README.tr.md)

### [PebbleShellAppSetup.exe dosyasını indir](https://github.com/anlyetim/pebble-shell/raw/main/standalone_app/PebbleShellAppSetup.exe)

<img src="images/setup-tr.png" width="560" alt="Kurulacağı yer, Windows açılınca başlat anahtarı ve Kur düğmesiyle kurulum penceresi">

</div>

## Neler var

[Windhawk modunda](../README.tr.md) olan her şey:

- Ekranın istediğin kenarında, üçü cam dokuz biçimde çubuk; diğer programların tepsi simgeleriyle. Bölümlerini ve düğmelerini sürükleyerek yerleştirirsin
- Çubuğun biçimini alan ya da ayrı seçilen bildirim merkezi ve küçük paneller
- Akıcı hareket eden döşemeli ya da serbest pencereler, ince ya da kalın kenarlık, çalışma alanları ve Alt+Tab
- Saydam pencereler, istersen arkaları bulanık; aktif olmayan pencereleri karartma
- Win+X ya da Win+Z basılıyken imlecin altındaki pencere taşınır ya da boyutlanır; Win+V pano geçmişini açar
- Çalışma alanları ve paneller için Win + fare tekerleği ile üç ve dört parmaklı touchpad hareketleri
- Arama, Çalıştır, emoji ve pano panelleri
- Hızlı ayarlar, takvim, yapılacaklar ve zamanlayıcılarla yan panel; Pebble'ın kendi bildirim kartları
- Dosya Gezgini, eski pencereler, mesaj kutuları, Aç ve Kaydet, kayarak açılan sağ tık menüleri, Windows'un Ayarlar uygulaması ve Görev Yöneticisi Pebble'ın renklerinde; açarsan Terminal, PowerShell ve cmd de
- Müzik, sistem yükü, oturum ekranı, Caps, Num ve Scroll Lock göstergesi, dokuz renk şeması, birlikte gelen dört yazı tipi ve 12 dil

Bu sürüm **v1.0.1**, bu depodaki [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) ile aynı.

## Uygulama mı, mod mu?

| | Uygulama | [Windhawk modu](../README.tr.md) |
| --- | :---: | :---: |
| Windhawk gerekir | Hayır | Evet |
| Yukarıdakilerin hepsi | Var | Var |
| "Rahatsız etme" Windows'unkini de açar | Evet, kapatılabilir | Hayır |
| Görev Yöneticisi Pebble'ın renklerinde | Bir kez yönetici izni verince | Var |

İkisi birlikte çalışmaz. Uygulamayı kurmadan önce modu Windhawk'ta kapat.

## Nasıl kullanılır

**1.** `PebbleShellAppSetup.exe` dosyasını aç. Nereye kurulacağını (ilk başta kendi `AppData\Local\Programs\PebbleShell` klasörün) ve Windows açılınca başlayıp başlamayacağını seç, sonra **Kur**'a bas. Yönetici izni istemez.

**2.** Ayarlar için Pebble Shell'i ikinci kez aç ya da yan paneldeki dişliye bas.

**3.** Kapatmak için **Ayarlar > Hakkında > Pebble Shell'i kapat**. Görev çubuğu, gizli pencereler ve renklenen bütün programlar eski haline döner.

**4.** Güncellemek için daha yeni kurulum programını aç ve **Güncelle**'ye bas. Ayarların kalır. Kurulum programı hangi sürümü kuracağını ve sende hangisinin olduğunu yazar; uygulamada **Ayarlar > Hakkında** sayfasında görünür.

**5.** Kaldırmak için kurulum programında **Kaldır**'a bas ya da **Windows Ayarları > Uygulamalar > Pebble Shell**. Ayarlarını da siler.

Moddan mı geçiyorsun? Orada **Ayarlar > Yedek** bölümünden ayarlarını dışa aktar, burada içe aktar.

## Bilmen iyi olur

- **Yeni bir uygulama** ve tek bir Windows 11 bilgisayarda denendi. Sorun olursa [bildir](https://github.com/anlyetim/pebble-shell/issues).
- Programları renklendirmek için iki küçük yardımcı, Pebble'ın renklendirme kütüphanesini o programların içine yükler; Windhawk da mod için aynısını yapar. Oyunlara ve hile korumalı programlara dokunulmaz. Pebble Shell kapanınca ya da çökünce programlar eski renklerine döner.
- Görev Yöneticisi yönetici olarak çalışır. Onu renklendirmek için **Ayarlar > Sistem uygulamaları > Görev Yöneticisi'ne eriş** anahtarını aç: Windows bir kez sorar ve bir zamanlanmış görev kurulur. Pebble Shell kaldırılınca o da kaldırılır.
- Touchpad hareketleri başta kapalıdır (**Ayarlar > Touchpad**). Açıkken Windows'un aynı parmaklar için kendi hareketleri kapanır; Pebble Shell kapanınca, çökünce ya da kaldırılınca geri gelir.
- Win+X, Win+Z ve Win+V, Windows'un kendi kısayollarının yerine geçer. Geri vermek için **Ayarlar > Kısayollar**'dan değiştir ya da boşalt; kabuğun pano geçmişi kapalıyken Win+V zaten Windows'undur.
- **Ayarlar > Sistem uygulamaları > Terminal, PowerShell ve cmd temayı izlesin** başta kapalıdır. Terminal'in ayar dosyasını, eski konsol penceresinin renklerini ve PowerShell'in başlangıç dosyasını değiştirir. Kapatınca, Pebble Shell kapanınca, çökünce ya da kaldırılınca hepsi eski haline döner.
- Cam; pil tasarrufunda, uzak bağlantıda ve Windows'un saydamlık efektleri kapalıyken düz renk olur. Cam ve bulanıklık iki ekranla, uygulamada ayrıca gerçek Wallpaper Engine ile denenmedi.
- League of Legends'a dokunulmaması amaçlanıyor, ama gerçek oyunla denenmedi.
- Windows görev çubuğu varsayılan olarak gizlenir; tepsi simgeleri çubukta durur.
- Yönetici olarak çalışan pencereler taşınamaz ve gizlenemez. Böyle bir pencere öndeyken kısayollar çalışmaz.
- Ayarlar `%LOCALAPPDATA%\PebbleShell` klasöründe durur. Telemetri ve güncelleme denetimi yoktur.

## Windows'un uyarısı

Dosyalar imzasız ve uygulama diğer programlara kod yüklediği için SmartScreen ya da antivirüs uyarı verebilir. Doğru dosya olduğunu şöyle kontrol edebilirsin:

```powershell
(Get-FileHash .\PebbleShellAppSetup.exe).Hash
```

SHA-256: `bc8ca6af8d588f79a6d5bdf444c380ca1cf80cd76e84998e39b1eaac7d2281e4`

## Kendin derle

Yalnızca Windhawk gerekir, onun derleyicisi kullanılır. Bu klasörde:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

[pebble-shell.wh.cpp](../pebble-shell.wh.cpp) dosyasını okur, [src/patches.txt](src/patches.txt) içindeki küçük değişiklikleri uygular ve `out` klasörüne yazar: `PebbleShell.exe`, iki yardımcı, iki kütüphane ve hepsini taşıyan `PebbleShellAppSetup.exe`. Yukarıdaki indirme, bu depodaki modla bu şekilde derlendi.

Lisans: [GPL-3.0](../LICENSE). Kancalar için [MinHook](third_party/minhook/LICENSE.txt) kullanılır. Kurulum penceresinin görünüşü [Pebble Shell Windhawk Installer](../installer/README.tr.md)'dan gelir. Emeği geçen herkese [teşekkürler](../README.tr.md#teşekkürler).
