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

İçindeki sürüm **1.0 · r49**, bu depodaki [pebble-shell.wh.cpp](../pebble-shell.wh.cpp) ile aynı.

## Nasıl kullanılır

**1.** [Windhawk](https://windhawk.net) yoksa önce onu kur. O olmadan kurulum hiçbir şeyi değiştirmez, yalnızca bağlantıyı gösterir.

<img src="images/windhawk-tr.png" width="420" alt="Önce Windhawk gerekli">

**2.** `PebbleShellWindhawkInstaller.exe` dosyasını aç, **Kur** ya da **Güncelle** düğmesine bas ve yönetici iznini ver. Kod bilgisayarında derlenir, yaklaşık yarım dakika sürer.

<img src="images/working-tr.png" width="420" alt="Derleniyor"> <img src="images/done-tr.png" width="420" alt="Pebble Shell açıldı">

**3.** Kaldırmak için kurulumu yeniden açıp **Kaldır**'a bas. Windhawk ve diğer modların kalır.

<img src="images/update-tr.png" width="420" alt="Güncelle ve Kaldır düğmeleri"> <img src="images/remove-tr.png" width="420" alt="Pebble Shell kaldırılsın mı?">

## Bilmen iyi olur

- **Yeni bir program.** Kurma, güncelleme, yarıda bozulma ve kaldırma ayrı bir deneme alanında denendi. Yönetici izniyle tam kurulum henüz denenmedi. Ayrıntılar: [TESTING.md](TESTING.md). Sorun olursa [bildir](https://github.com/anlyetim/pebble-shell/issues).
- Önce her şey yedeklenir. Bir adım bozulursa ya da elektrik kesilirse kurulum eski haline döndürür.
- Windows 11, 64 bit Intel ya da AMD bilgisayar ve normal (taşınabilir olmayan) Windhawk 1.x gerekir. Değilse bunu söyleyip durur.
- Hiçbir şey indirmez, hiçbir şey göndermez. Günlük dosyası `C:\ProgramData\PebbleShellSetup\setup.log`, içinde kullanıcı adın geçmez.

## Windows'un uyarısı

Dosya imzasız olduğu için SmartScreen ya da antivirüs uyarı verebilir. Doğru dosya olduğunu şöyle kontrol edebilirsin:

```powershell
(Get-FileHash .\PebbleShellWindhawkInstaller.exe).Hash
```

SHA-256: `67908f8f593874dbc939ddcf4c9bd75c8ac2620ce2463dc322d725334829241d`

## Kendin derle

Yalnızca Windhawk gerekir, onun derleyicisi kullanılır. Bu klasörde:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Sonuç `dist` klasörüne yazılır. SHA-256 değeri yukarıdakinden farklı çıkar, çünkü derleme zamanı da dosyanın içinde.

Lisans: [GPL-3.0](../LICENSE)
