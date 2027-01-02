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
- Çubuğa sabitlenen uygulamalar, dosyalar ve kısayollar; istersen görev çubuğu gibi tüm açık uygulamalar. Bir şeyi açık bir uygulamanın üstüne sürükleyince penceresi öne gelir
- Çubuğun olmadığı istediğin kenarda, istediğin boyutta, açık uygulamaların ve kendi sabitlediklerinin durduğu bir dock: üstüne gelince uygulamanın pencereleri görünür ve çarpıyla kapanır, küçültülen pencereler ona iner (başta kapalı)
- Tek tıkla hazır görünümler ve tek tıkla geri dönüş: Mac gibi, Windows gibi ya da Hyprland gibi
- Düğme olarak ya da çubuğun ucunda şerit olarak masaüstünü göster; cam biçimlerde imleci izleyen bir ışık ya da cam damlası (hepsi başta kapalı)
- Tıklayarak seçilen saat ve tarih: saniye, 12 ya da 24 saat, haftanın günü, yıl ve dahası
- Çubuğun biçimini alan ya da ayrı seçilen bildirim merkezi ve küçük paneller
- Akıcı hareket eden döşemeli ya da serbest pencereler, ince ya da kalın kenarlık, çalışma alanları ve Alt+Tab; büyütülen pencerede boşluklar, kenarlık ve çubuk yerinde kalır
- Pencere grupları: Win+G pencereleri sekmeler gibi tek yerde toplar, küçük bir çentik hepsini gösterir
- Saydam pencereler, istersen arkaları bulanık; aktif olmayan pencereleri karartma
- Seçtiğin tuş (Win, Ctrl, Alt ya da Shift) basılıyken fareyle taşıma, boyutlandırma ve çalışma alanı değiştirme; Win+X ve Win+Z imlecin altındaki pencereyi taşır ya da boyutlandırır; Win+V pano geçmişini açar, ok tuşları ve Enter ile ya da fareyle kullanılır
- Gizli pencere (scratchpad): Win+Y ile her şeyin üstüne gelen ve yine kaybolan tek bir pencere; Win+Shift+Y öndeki pencereyi oraya gönderir
- Çalışma alanları ve paneller için Win + fare tekerleği ile üç ve dört parmaklı touchpad hareketleri
- Uygulamaları kısa adlarıyla da bulan arama (lol, vscode, ps), yeni kurduklarını da; Çalıştır, emoji ve pano panelleri
- Hızlı ayarlar, takvim, yapılacaklar ve zamanlayıcılarla yan panel; Pebble'ın kendi bildirim kartları, istersen bildirimler Windows'a kalır
- Ses çubuğuna sağ tıklayınca her uygulamanın kendi sesi; bir AI halkasına tıklayınca o yapay zekâ açılır. Claude'un uygulaması yarım saattir ölçmediyse halkası gri olur; o uygulamanın tepsi simgesi varsa panelde, Claude'un tepsi menüsünü açan **Yenile** düğmesi çıkar
- Dosya Gezgini, eski pencereler, mesaj kutuları, Aç ve Kaydet, kayarak açılan sağ tık menüleri, Windows'un Ayarlar uygulaması ve Görev Yöneticisi Pebble'ın renklerinde; açarsan Terminal, PowerShell ve cmd de
- Sürücüsü bilinen fare, klavye, kulaklık ve oyun kollarının pili; Wi-Fi'ye sağ tıklayınca ağlar listelenir, oradan bağlanır ya da ayrılırsın
- Seçtiğin yerin hava durumu çubukta (başta kapalı)
- Uzun şarkı adları kayan müzik bölümü, sistem yükü, oturum ekranı, Caps, Num ve Scroll Lock göstergesi, giriş dili düğmesi, on renk şeması (KATANA yeni), kendi yaptığın temalar ve duvar kâğıdından renkler, birlikte gelen beş yazı tipi, yedi simge paketi ve 12 dil
- Temanın renklerinde kendi duvar kâğıtları ya da senin seçtiğin bir resim (başta kapalı)

Bu sürüm **v1.0.5**, bu depodaki [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) ile aynı.

## Uygulama mı, mod mu?

| | Uygulama | [Windhawk modu](../README.tr.md) |
| --- | :---: | :---: |
| Windhawk gerekir | Hayır | Evet |
| Yukarıdakilerin hepsi | Var | Var |
| "Rahatsız etme" Windows'unkini de açar | Evet, kapatılabilir | Hayır |
| Yeni sürüme kendisi bakar | Evet, kapatılabilir | Hayır |
| Görev Yöneticisi Pebble'ın renklerinde | Bir kez yönetici izni verince | Var |

İkisi birlikte çalışmaz. Uygulamayı kurmadan önce modu Windhawk'ta kapat.

## Nasıl kullanılır

**1.** `PebbleShellAppSetup.exe` dosyasını aç. Nereye kurulacağını (ilk başta kendi `AppData\Local\Programs\PebbleShell` klasörün) ve Windows açılınca başlayıp başlamayacağını seç, sonra **Kur**'a bas. Yönetici izni istemez. Kurulum programı GitHub'daki en yeni sürüme bakar ve açtığın dosya eski olsa bile onu kurar. Bağlantı yoksa kendi içindeki sürümü kurar.

**2.** Ayarlar için Pebble Shell'i ikinci kez aç ya da yan paneldeki dişliye bas.

**3.** Kapatmak için **Ayarlar > Hakkında > Pebble Shell'i kapat**. Görev çubuğu, gizli pencereler ve renklenen bütün programlar eski haline döner.

**4.** Yeni sürüm çıkınca Pebble Shell bir kez bildirim gösterir. Tıklayınca yeni sürüm indirilir, denetlenir ve kurulur, sonra Pebble Shell yeniden açılır. Ayarların kalır. Bildirimi kapatırsan **Güncelle** düğmesi **Ayarlar > Hakkında** sayfasında bekler. Kurulum programını açıp **Güncelle**'ye basmak da aynı işi görür. Uygulamada bu özellik v1.0.1r1 ile başlar; v1.0.1 ya da daha eskisinden geçmek için yeni kurulum programını bir kez aç.

**5.** Kaldırmak için kurulum programında **Kaldır**'a bas ya da **Windows Ayarları > Uygulamalar > Pebble Shell**. Ayarlarını ve sabitlenen kısayolların kopyalarını da siler.

Moddan mı geçiyorsun? Orada **Ayarlar > Hakkında > Yedek** bölümünden ayarlarını dışa aktar, burada içe aktar.

## Bilmen iyi olur

- **Yeni bir uygulama** ve tek bir Windows 11 bilgisayarda, ARM için de bir deneme makinesinde denendi. Sorun olursa [bildir](https://github.com/anlyetim/pebble-shell/issues).
- **ARM bilgisayarlar:** ARM için Windows 11'de aynı kurulum ARM64 dosyalarını koyar, böylece Dosya Gezgini ve diğer ARM64 programları da Pebble'ın renklerini alabilir. Pebble Shell'in kendisi ve 32 bit programlar orada öykünmeyle çalışır; öykünen x64 programlar kendi renklerinde kalır. GitHub'ın gerçek bir ARM64 Windows 11 deneme makinesinde sınandı, ama henüz kimsenin kendi ARM bilgisayarında çalışmadı. Gördüklerini lütfen [bildir](https://github.com/anlyetim/pebble-shell/issues).
- Programları renklendirmek için iki küçük yardımcı, Pebble'ın renklendirme kütüphanesini o programların içine yükler; Windhawk da mod için aynısını yapar. Oyunlara ve hile korumalı programlara dokunulmaz. Pebble Shell kapanınca ya da çökünce programlar eski renklerine döner.
- Görev Yöneticisi yönetici olarak çalışır. Onu renklendirmek için **Ayarlar > Sistem > Daha fazla > Görev Yöneticisi'ne eriş** anahtarını aç: Windows bir kez sorar ve bir zamanlanmış görev kurulur. Pebble Shell kaldırılınca o da kaldırılır.
- Touchpad hareketleri başta kapalıdır (**Ayarlar > Tuşlar ve fare**). Açıkken Windows'un aynı parmaklar için kendi hareketleri kapanır; Pebble Shell kapanınca, çökünce ya da kaldırılınca geri gelir.
- Win+X, Win+Z ve Win+V, Windows'un kendi kısayollarının yerine geçer. Geri vermek için **Ayarlar > Tuşlar ve fare** sayfasından değiştir ya da boşalt, Win+Y ve Win+Shift+Y için de öyle; Win+G **Ayarlar > Pencereler** sayfasındadır; kabuğun pano geçmişi kapalıyken Win+V zaten Windows'undur.
- **Ayarlar > Sistem > Terminal, PowerShell ve cmd temayı izlesin** başta kapalıdır. Terminal'in ayar dosyasını, eski konsol penceresinin renklerini ve PowerShell'in başlangıç dosyasını değiştirir. Kapatınca, Pebble Shell kapanınca, çökünce ya da kaldırılınca hepsi eski haline döner.
- Cam; pil tasarrufunda, uzak bağlantıda ve Windows'un saydamlık efektleri kapalıyken düz renk olur. Cam ve bulanıklık iki ekranla, uygulamada ayrıca gerçek Wallpaper Engine ile denenmedi.
- League of Legends'a dokunulmaması amaçlanıyor, ama gerçek oyunla denenmedi.
- Duvar kâğıdı Pebble Shell kapanınca yerinde kalır. Eskisi, bu özelliği kapatınca, bir çökmeden sonra ve Pebble Shell'i kaldırınca geri gelir. Resimler `%LOCALAPPDATA%\PebbleShell\Wallpapers` klasöründedir. En çok 40 MB'ı hazır tutulur; Boya tasarımı ayrıca Full HD ekran için yaklaşık 5 MB, 4K için 18 MB yer kaplar. Pebble Shell kaldırılınca silinirler. Uygulamada gerçek masaüstünde denenmedi.
- Windows görev çubuğu varsayılan olarak gizlenir; tepsi simgeleri çubukta durur. Dock, görev çubuğuyla birlikte kullanılamaz ve çubukla aynı kenarda durmaz.
- **Ayarlar > Bildirim ve araçlar > Gösteren** bildirimleri Windows'a geri verir: Pebble kart göstermez, bildirimleri okumaz ve Windows'un rahatsız etme ayarına dokunmaz. Yalnızca yeni Pebble Shell sürümü yine kendi kartıyla haber verilir. Bu ve dock; canlı önizlemeleri ve ona inen pencerelerle birlikte, uygulamada gerçek masaüstünde denenmedi.
- Yönetici olarak çalışan pencereler taşınamaz ve gizlenemez. Böyle bir pencere öndeyken kısayollar çalışmaz. Düğmeleri de kendinde kalır: gizli çubuk onların üstüne gelmez.
- Ayarlar `%LOCALAPPDATA%\PebbleShell` klasöründe durur. Kurulu bir uygulamaya ait olmayan bir kısayolu sabitlersen oradaki `Pins` klasörüne kopyası konur, böylece ilkini silebilirsin. Çubuktan kaldırınca kopya da silinir. Telemetri yoktur.
- Hava durumu, **Ayarlar > Çubuk > Hava durumu'nun dişlisi** altından açıp bir yer seçene kadar kapalıdır. Sonra [Open-Meteo.com](https://open-meteo.com/)'a 20 dakikada bir, HTTPS ile, o yerin yaklaşık 1 km'ye yuvarlanmış koordinatlarıyla sorulur. Yer ararken yazdığın metin, ülke ve dil de gider. Her web sitesi gibi IP adresini görür ve 90 güne kadar saklayabilir. Hava verisi: Open-Meteo.com (CC BY 4.0), yerler: [GeoNames](https://www.geonames.org/) (CC BY 4.0).

## Güncelleme denetimi

- **Ne zaman:** Uygulama açıldıktan birkaç dakika sonra, ardından günde bir kez sorar; oyun ya da tam ekran bir program öndeyken sormaz. **Ayarlar > Hakkında > Güncellemelere bak** anahtarıyla kapatılır. Kurulum programı, penceresi her açıldığında sorar.
- **Ne sorulur:** En yeni sürümü söyleyen `github.com/anlyetim/pebble-shell/releases/latest` adresi ve o sürümün `SHA256SUMS.txt` dosyası. Kurulum dosyası ancak sen tıklayınca indirilir. Sen, bilgisayarın ya da sürümün hakkında bir şey gönderilmez. Her web sayfasında olduğu gibi GitHub IP adresini görür.
- **Ne denetlenir:** Dosyanın SHA-256 değeri o sürümünkiyle, içindeki sürüm numarası da adıyla aynı olmalıdır. Değilse dosya açılmadan silinir. Daha eski bir sürüm hiçbir zaman kurulmaz. Güncelleme olmazsa elindeki sürüm çalışmaya devam eder ve sana söyler.
- **Neye yetmez:** SHA-256 değeri dosyayla aynı yerden gelir. Bozuk indirmeyi yakalar, ama biri bu projenin GitHub hesabını ele geçirirse seni korumaz.

## Windows'un uyarısı

Dosyalar imzasız ve uygulama diğer programlara kod yüklediği için SmartScreen ya da antivirüs uyarı verebilir. Doğru dosya olduğunu şöyle kontrol edebilirsin:

```powershell
(Get-FileHash .\PebbleShellAppSetup.exe).Hash
```

SHA-256: `f3997489d4c76cd3368332f9052653cac7a4b754780a10c70a2175f9b82a017e`

## Kendin derle

Yalnızca Windhawk gerekir, onun derleyicisi kullanılır. Bu klasörde:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

[pebble-shell.wh.cpp](../pebble-shell.wh.cpp) dosyasını okur, [src/patches.txt](src/patches.txt) içindeki küçük değişiklikleri uygular ve `out` klasörüne yazar: `PebbleShell.exe`, iki yardımcı, iki kütüphane ve hepsini taşıyan `PebbleShellAppSetup.exe`. Yukarıdaki indirme, bu depodaki modla bu şekilde derlendi.

Lisans: [GPL-3.0](../LICENSE). Kancalar için [MinHook](third_party/minhook/LICENSE.txt), ARM64 programlarında [kendi kodu](src/host/hook_arm64.h) kullanılır. [Simgeler](third_party/icons/LICENSE.txt) Material Symbols (Apache 2.0), Ionicons, Phosphor, Fluent System Icons, Tabler ve Pixelarticons (MIT). Kurulum penceresinin görünüşü [Pebble Shell Windhawk Installer](../installer/README.tr.md)'dan gelir. Emeği geçen herkese [teşekkürler](../README.tr.md#teşekkürler).
