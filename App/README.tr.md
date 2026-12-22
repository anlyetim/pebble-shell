<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell Uygulaması

**Pebble Shell'in bağımsız Windows uygulaması. Windhawk gerekmez.**

[English](README.md) · **Türkçe** · [Pebble Shell'e dön](../README.tr.md)

### [PebbleShell.exe dosyasını indir](https://github.com/anlyetim/pebble-shell/raw/main/App/PebbleShell.exe)

</div>

> [!IMPORTANT]
> **Uygulama şu anda Win32 temalarını değiştirmeyi desteklemiyor.** Mesaj kutuları, sağ tık menüleri, Aç ve Kaydet, Denetim Masası, Kayıt Defteri ve diğer eski pencereler Windows'un görünümünde kalır. Dosya Gezgini, Görev Yöneticisi ve Windows'un Ayarlar uygulaması da temaya uymaz. Bunların anahtarları ayarlarda görünür ama bir şey yapmaz. Bunları istiyorsan [Windhawk modunu](../README.tr.md) kullan.

## Neler var

- Ekranın istediğin kenarında, altı biçimde çubuk
- Döşemeli ya da serbest pencereler, çalışma alanları ve Alt+Tab
- Arama, Çalıştır, emoji ve pano panelleri
- Hızlı ayarlar, takvim, yapılacaklar ve zamanlayıcılarla yan panel
- Müzik, sistem yükü, oturum ekranı, dokuz renk şeması ve 12 dil

## Uygulama mı, mod mu?

| | Uygulama | [Windhawk modu](../README.tr.md) |
| --- | :---: | :---: |
| Windhawk gerekir | Hayır | Evet |
| Çubuk, pencereler, çalışma alanları, arama, yan panel | Var | Var |
| Win32 pencereleri, Dosya Gezgini, Görev Yöneticisi ve Ayarlar için tema | Henüz yok | Var |
| Çubukta diğer programların tepsi simgeleri | Henüz yok | Var |
| Pebble'ın kendi bildirim kartları | Henüz yok, Windows kendininkini gösterir | Var |

İkisi birlikte çalışmaz. Uygulamayı açmadan önce modu Windhawk'ta kapat.

## Nasıl kullanılır

**1.** `PebbleShell.exe` dosyasını aç. **Evet** dersen hesabına kurar ve Başlat'a ekler, **Hayır** dersen bulunduğu yerden çalışır. Yönetici izni istemez.

**2.** Ayarlar için uygulamayı ikinci kez aç ya da yan paneldeki dişliye bas.

**3.** Windows'la birlikte başlaması için **Ayarlar > Hakkında** sayfasını kullan. İlk başta kapalıdır.

**4.** Kapatmak için **Ayarlar > Hakkında > Pebble Shell'i kapat**. Görev çubuğu ve gizli pencereler geri gelir.

**5.** Kaldırmak için **Windows Ayarları > Uygulamalar > Pebble Shell**. Ayarlarını da siler.

Moddan mı geçiyorsun? Orada **Ayarlar > Yedek** bölümünden ayarlarını dışa aktar, burada içe aktar.

## Bilmen iyi olur

- **Yeni bir uygulama** ve tek bir Windows 11 bilgisayarda denendi. Sorun olursa [bildir](https://github.com/anlyetim/pebble-shell/issues).
- Windows görev çubuğu varsayılan olarak gizlenir. Tepsi simgelerine ihtiyacın varsa ayarlardan geri aç.
- Yönetici olarak çalışan pencereler taşınamaz ve gizlenemez. Böyle bir pencere öndeyken kısayollar çalışmaz.
- Uygulamanın "Rahatsız etme" ayarı Windows'unkini de açar. **Ayarlar > Bildirimler** bölümünden kapatabilirsin.
- Uygulama çökerse küçük bir ikinci kopyası gizli pencereleri ve değişen ayarları geri getirir.
- Ayarlar `%LOCALAPPDATA%\PebbleShell` klasöründe durur. Telemetri ve güncelleme denetimi yoktur.

## Windows'un uyarısı

Dosya imzasız olduğu için SmartScreen ya da antivirüs uyarı verebilir. Doğru dosya olduğunu şöyle kontrol edebilirsin:

```powershell
(Get-FileHash .\PebbleShell.exe).Hash
```

SHA-256: `f4c380c4f418cb8cdb7a3c2021423bd92ddc006c935d1aa86798d71e9d84bbc3`

## Kendin derle

Yalnızca Windhawk gerekir, onun derleyicisi kullanılır. Bu klasörde:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

[pebble-shell.wh.cpp](../pebble-shell.wh.cpp) dosyasını okur, [src/patches.txt](src/patches.txt) içindeki küçük değişiklikleri uygular ve sonucu `out` klasörüne yazar. SHA-256 değeri yukarıdakinden farklı çıkar.

Derleme ayrıca `PebbleShellHelper` ve `PebbleShellHost` dosyalarını üretir. Bunlar tema, tepsi simgeleri ve bildirim kartlarının henüz bitmemiş parçasıdır ve diğer programlara kod yükler. İndirilen sürümde yoktur.

Lisans: [GPL-3.0](../LICENSE). Kancalar için [MinHook](third_party/minhook/LICENSE.txt) kullanılır. Emeği geçen herkese [teşekkürler](../README.tr.md#teşekkürler).
