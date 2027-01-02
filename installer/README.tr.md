<div align="center">

<img src="../logo.svg" width="110" alt="Pebble Shell">

# Pebble Shell Windhawk Installer

**Pebble Shell'in Windhawk sürümünü tek tıkla kurar ya da günceller.**<br>
**Windhawk istemiyorsan [bağımsız uygulamayı](../standalone_app/README.tr.md) kullan.**

[English](README.md) · **Türkçe** · [Pebble Shell'e dön](../README.tr.md)

### [PebbleShellWindhawkInstaller.exe dosyasını indir](https://github.com/anlyetim/pebble-shell/raw/main/installer/PebbleShellWindhawkInstaller.exe)

<img src="images/ready-tr.png" width="560" alt="Kur düğmesi olan kurulum penceresi">

</div>

## Ne yapıyor

- **Pebble Shell sende yoksa:** Windhawk'a ekler ve açar.
- **Zaten varsa:** bu kurulumun içindeki sürüme günceller. Ayarların kalır, yalnızca yeni ayarlar eklenir.
- **Kodu Windhawk'a elle yapıştırdıysan:** o kopyayı kapatır, ayarlarını alır.

İçindeki sürüm **v1.0.5**, bu depodaki [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) ile aynı.

## Nasıl kullanılır

**1.** [Windhawk](https://windhawk.net) yoksa önce onu kur. O olmadan kurulum hiçbir şeyi değiştirmez, yalnızca bağlantıyı gösterir.

<img src="images/windhawk-tr.png" width="420" alt="Önce Windhawk gerekli">

**2.** `PebbleShellWindhawkInstaller.exe` dosyasını aç, **Kur** ya da **Güncelle** düğmesine bas ve yönetici iznini ver. Kod bilgisayarında derlenir, birkaç dakika sürer (hızlı bir bilgisayarda yaklaşık 2,5 dakika, ARM'da daha uzun).

<img src="images/working-tr.png" width="420" alt="Derleniyor"> <img src="images/done-tr.png" width="420" alt="Pebble Shell açıldı">

**3.** Kaldırmak için kurulumu yeniden açıp **Kaldır**'a bas. Windhawk ve diğer modların kalır.

<img src="images/update-tr.png" width="420" alt="Güncelle ve Kaldır düğmeleri"> <img src="images/remove-tr.png" width="420" alt="Pebble Shell kaldırılsın mı?">

## İnternete çıkar: en yeni sürüm

v1.0.1'den sonraki sürümden itibaren kurulum açılınca GitHub'a en yeni Pebble Shell sürümünü sorar. Pencere hemen açılır, yanıt birkaç saniye içinde gelir. GitHub'daki sürüm dosyanın içindekinden yeniyse pencere onu önerir:

<img src="images/up-newer-tr.png" width="420" alt="Pebble Shell v9.9.9 çıktı, İndir ve Kur düğmeleri">

- **İndir**, o sürümün kendi `PebbleShellWindhawkInstaller.exe` ve `SHA256SUMS.txt` dosyalarını `github.com/anlyetim/pebble-shell/releases` adresinden kendine ait yeni bir klasöre indirir, SHA-256'yı ve dosyanın kendini o sürüm olarak tanıttığını denetler, sonra başlatır. Kurulumu yeni sürüm kendi kodu ve kendi adımlarıyla yapar. O bir daha aramaz.
- Yanındaki **Kur**, bu dosyanın içindeki sürümü internete çıkmadan kurar.
- GitHub'daki sürüm daha eski ya da aynıysa asla indirilmez.
- 6 saniyede yanıt yoksa, internet yoksa, indirme yarıda kaldıysa ya da SHA-256 yanlışsa pencere bunu söyler ve içindeki sürümü önerir. Denetimden geçmeyen dosya asla başlatılmaz.
- Yalnızca github.com ile https üzerinden konuşur. Sen ya da bilgisayarın hakkında hiçbir şey göndermez: `PebbleShellInstaller` adıyla sade istekler, çerez yok.
- Atlamak için: `PebbleShellWindhawkInstaller.exe --no-update`.

**Denetimin yapamadığı:** SHA-256 dosyayla aynı yerden gelir. Bozuk indirmeleri yakalar, başkasının eline geçmiş bir GitHub hesabını değil.

## Bilmen iyi olur

- **Yeni bir program.** Yönetici izniyle tam güncelleme bir Windows 11 bilgisayarda sorunsuz geçti. Başka bilgisayarlarda henüz denenmedi. Ayrıntılar: [TESTING.md](TESTING.md). Sorun olursa [bildir](https://github.com/anlyetim/pebble-shell/issues).
- Önce her şey yedeklenir. Bir adım bozulursa ya da elektrik kesilirse kurulum eski haline döndürür.
- Windows 11, 64 bit Intel, AMD ya da ARM bilgisayar ve normal (taşınabilir olmayan) Windhawk 1.x ya da 2.x gerekir. Değilse bunu söyleyip durur. ARM'da, Windhawk gibi ARM sürümünü de derler.
- **Windhawk 2** geliştirme araçları olmadan gelir, kurulumun derlemek için bunlara ihtiyacı var. O zaman bunu söyler ve adımları gösterir: Windhawk'ta **Yeni Mod Oluştur**, ardından **Install development tools**. **Windhawk'ı aç** düğmesi onu açar; araçlar gelince kurulum bunu kendisi görür. O zamana kadar hiçbir şey değiştirilmez.
- Penceresiz (`--install`, yönetici olarak) çalışınca çıkış kodu: 0 bitti, 1 olmadı, 3 iptal, 4 Windhawk'ın geliştirme araçları yok.
- GitHub'a en yeni sürümü sormak dışında (yukarıda) hiçbir şey indirmez, hiçbir şey göndermez. Günlük dosyası `C:\ProgramData\PebbleShellSetup\setup.log`, içinde kullanıcı adın geçmez.

## Windows'un uyarısı

Dosya imzasız olduğu için SmartScreen ya da antivirüs uyarı verebilir. Doğru dosya olduğunu şöyle kontrol edebilirsin:

```powershell
(Get-FileHash .\PebbleShellWindhawkInstaller.exe).Hash
```

SHA-256: `cdc77034d88253da01bada11d9b13b9fd78dc4a444341473f4babd69424f0bbe`

## Kendin derle

Yalnızca Windhawk gerekir, onun derleyicisi kullanılır. Bu klasörde:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Sonuç `dist` klasörüne yazılır. SHA-256 değeri yukarıdakinden farklı çıkar, çünkü derleme zamanı da dosyanın içinde.

Lisans: [GPL-3.0](../LICENSE)
