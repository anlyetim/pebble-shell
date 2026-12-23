# Changelog · Sürüm Geçmişi

**Current / Güncel: Pebble Shell v1.0r58** (2026-12-23)

**English:** The store version stays **1.0** until the submission is accepted; the r numbers are our local releases.

**Türkçe:** Mağazadaki sürüm numarası başvuru kabul edilene kadar **1.0** kalır; r numaraları bizim yerel sürümlerimiz.

Submission / Başvuru: [windhawk-mods #8997](https://github.com/ramensoftware/windhawk-mods/pull/8997)

## Pebble Shell 1.0 (r1 – r56)

| Version | Date | English | Türkçe |
| --- | --- | --- | --- |
| **v1.0r61** | 2026-12-24 | Floating windows no longer go behind a tile for a moment when the focus changes, by click, by key or with the focus following the pointer: over tiles they are kept always on top, below the bar, panels and menus. They make way while a game, a fullscreen or a maximized window is on their part of the display. Windows of programs running as administrator can still flicker when the shell itself does not run as one | Yüzen pencereler odak değişirken artık bir an bile döşenmişlerin arkasına geçmiyor; tıklayınca da, tuşla da, odak imleci takip ederken de: döşenmişlerin üstündeyken hep üstte tutuluyorlar, çubuğun, panellerin ve menülerin altında kalıyorlar. Bulundukları yerde oyun, tam ekran ya da büyütülmüş bir pencere varken yol veriyorlar. Kabuk yönetici olarak çalışmıyorsa, yönetici olarak çalışan programların pencereleri yine titreyebilir |
| v1.0r60 | 2026-12-24 | Windows are tiled on a computer where every program runs as administrator (User Account Control off); they opened floating or in full size there. A program that maximizes itself while it starts becomes a tile too; one maximized by hand stays so. Floating windows always stay above the tiles, whatever their size and also after being dragged to another display by a title bar of their own, like the Riot and League clients; a tile under a large one is reached by minimizing or tiling the floating window. League of Legends is left alone also when its program cannot be read, and a game recognized late gets its own place and size back | Her programın yönetici olarak çalıştığı bilgisayarda (Kullanıcı Hesabı Denetimi kapalıyken) da pencereler döşeniyor; orada yüzen ya da tam boy açılıyorlardı. Açılırken kendini büyüten program da döşeniyor; elle büyütülen büyük kalıyor. Yüzen pencereler, boyutu ne olursa olsun ve Riot ile LoL istemcisi gibi kendi başlığından başka monitöre sürüklense de hep döşenmişlerin önünde; büyük bir yüzenin arkasındakine onu küçülterek ya da döşeyerek ulaşılıyor. League of Legends, programı okunamasa da olduğu gibi bırakılıyor, geç tanınan oyun kendi yerine ve boyutuna dönüyor |
| v1.0r59 | 2026-12-23 | The mod can be turned off, on again and updated while themed programs, menus and questions are open, without any of them having to be started again: it no longer keeps itself loaded when some of its code is still in use, because none is. In a 32-bit program with a question open it is gone as soon as that question is closed. Asked for by the store's review; nothing new otherwise | Temalı programlar, menüler ve soru pencereleri açıkken mod kapatılıp açılabiliyor ve güncellenebiliyor, hiçbirini yeniden başlatmak gerekmiyor: kodunun bir kısmı kullanımdayken kendini hafızada tutmuyor, çünkü artık kullanımda kalan kod yok. 32 bit bir programda soru penceresi açıksa, o kapanınca hemen çıkıyor. Mağaza incelemesinin isteği; başka yenilik yok |
| v1.0r58 | 2026-12-23 | Win+X and Win+Z work on every window: after the first one they let go at once of any other. The focus under the pointer also follows from the desktop, and is asked for again when Windows refuses it; the border always shows the window that really has it. A program running as administrator gets the focus with a click only, because Windows passes no keys to the shell while it has it | Win+X ve Win+Z her pencerede çalışıyor: ilk pencereden sonra diğerlerini hemen bırakıyorlardı. İmleci takip eden odak masaüstünden de pencereye geçiyor, Windows reddederse yeniden deneniyor; kenarlık her zaman odağın gerçekten olduğu pencerede. Yönetici olarak çalışan program odağı yalnızca tıklayınca alıyor, çünkü odak ondayken Windows tuşları kabuğa iletmiyor |
| v1.0r57 | 2026-12-23 | Win+X moves and Win+Z resizes the window under the pointer while they are held, like Win with the left or right mouse button; both can be changed or cleared in Shortcuts > Mouse, then Windows has them back. Win+V opens the shell's clipboard history, as long as that is on. Clicking an entry there pastes it again. Touchpad swipes: Windows' own for the same fingers are off at once and not only after signing in again, also when they are changed in Windows meanwhile; the problem report has a touchpad part. The version (v1.0r57) is on the About page and at the top of the description in Windhawk | Basılı tutulunca Win+X imlecin altındaki pencereyi taşıyor, Win+Z boyutlandırıyor, Win ile sol ya da sağ fare tuşu gibi; ikisi de Kısayollar > Fare'den değiştirilip kaldırılabiliyor, o zaman tuşlar Windows'a dönüyor. Win+V, pano geçmişi açıkken kabuğun geçmişini açıyor. Oradaki bir girişe tıklayınca yeniden yapıştırıyor. Touchpad kaydırmaları: Windows'un aynı parmaklar için kendi hareketleri yeniden oturum açmayı beklemeden hemen kapanıyor, bu sırada Windows'ta değiştirilse bile; sorun raporunda touchpad bölümü var. Sürüm (v1.0r57) Hakkında sayfasında ve Windhawk'taki açıklamanın başında yazıyor |
| r56 | 2026-12-23 | Right-click menus no longer stay invisible: their animation gets along with Windows' own menu fade, and a menu that opens above the pointer slides upwards. Caps Lock, Num Lock and Scroll Lock show a small sign when they change, one for each key, on and off; Shortcuts > Lock keys turns it off | Sağ tık menüleri artık görünmez kalmıyor: animasyonları Windows'un kendi menü solmasıyla çakışmıyor, imlecin üstünde açılan menü yukarı doğru kayıyor. Caps Lock, Num Lock ve Scroll Lock değişince küçük bir gösterge çıkıyor, her tuş için açık ve kapalı ayrı simgeyle; Kısayollar > Kilit tuşları'ndan kapatılıyor |
| r55 | 2026-12-23 | Entries of the right-click menu without a picture of their own (View, Refresh, New ...) have their icons and taller rows again: the mod let go of the menu while it was still opening. Right-click menus slide and fade in as in Windows 11's own apps and fade out; this can be turned off in System apps | Sağ tık menüsünde kendi resmi olmayan girişlerin (Görünüm, Yenile, Yeni ...) simgeleri ve daha yüksek satırları geri geldi: mod, menü daha açılırken onu bırakıyordu. Sağ tık menüleri Windows 11'in kendi uygulamalarındaki gibi kayarak beliriyor ve solarak kapanıyor; Sistem sayfasından kapatılabiliyor |
| r54 | 2026-12-23 | Settings has a Touchpad page: three- and four-finger swipes change the workspace or open the workspaces or notification panel, each can be chosen, all of it can be off (it is at first); Windows' own swipes for those fingers step aside meanwhile. Workspaces are given to monitors with + and moved between them by dragging. The Switching section with the badge settings is gone. Focus under the pointer, the border and window transparency change at once | Ayarlarda Touchpad sayfası var: üç ve dört parmakla kaydırmak çalışma alanını değiştiriyor ya da çalışma alanları veya bildirim panelini açıyor, her biri ayrı seçiliyor, hepsi kapatılabiliyor (başta kapalı); Windows'un aynı parmaklar için kendi hareketleri bu sırada devre dışı kalıyor. Çalışma alanları monitörlere + ile ekleniyor, sürüklenerek aralarında taşınıyor. Rozet ayarlarıyla birlikte Geçiş bölümü kalktı. İmleci takip eden odak, kenarlık ve pencere saydamlığı anında değişiyor |
| r53 | 2026-12-23 | What is in a window is never stretched while it is resized: its frame follows the mouse evenly, the text keeps its size, and the program lays itself out again several times a second meanwhile. A part it has not drawn yet has the program's own background color. The thick border moves exactly with its window | Pencere boyutlanırken içindekiler hiç esnemiyor: çerçeve fareyi düzgün takip ediyor, yazılar boyutunu koruyor, program bu sırada saniyede birkaç kez yeniden yerleşiyor. Henüz çizilmemiş kısım programın kendi arka plan renginde görünüyor. Kalın kenarlık pencereyle birebir hareket ediyor |
| r52 | 2026-12-23 | Nothing turns black any more while windows are resized or rearranged: a window that grows keeps its old look, stretched, until its program has drawn the new part. While a divider is dragged only the pictures follow the mouse; the windows take their size when it rests or is let go. Invisible overlays (NVIDIA) no longer darken the picture | Pencereler boyutlanırken ve dizilirken artık hiçbir yer siyah olmuyor: büyüyen pencere, programı yeni kısmı çizene kadar eski görüntüsünü esneterek koruyor. Ayırıcı sürüklenirken yalnızca görüntüler fareyi takip ediyor; pencereler fare durunca ya da bırakılınca boyutlanıyor. Görünmez katmanlar (NVIDIA) artık görüntüyü karartmıyor |
| r51 | 2026-12-23 | Rearranging and resizing windows moves live pictures of them, evenly at the display's rate, and the windows themselves change size once; new windows grow into their place, and a springy motion can be chosen. Win + mouse wheel changes the workspace. The border around the focused window can be thick. With a fullscreen window, the bar comes back when another window comes to the front. Games are chosen in a list of apps, each program on its own. The bar is put together in one place: drag parts and quick buttons on and off it, the eye turns a part's preview on or off, and the simple bar of the other displays has a layout of its own. Google Sans, Inter, Nunito and JetBrains Mono are included | Pencereler dizilirken ve boyutlanırken canlı görüntüleri ekranın hızında düzgün hareket ediyor, kendileri bir kez boyutlanıyor; yeni pencereler yerine büyüyerek geliyor, yaylı hareket seçilebiliyor. Win + fare tekerleği çalışma alanını değiştiriyor. Odaktaki pencerenin kenarlığı kalın yapılabiliyor. Tam ekran pencere varken başka pencere öne gelince çubuk geri geliyor. Oyunlar uygulama listesinden, her program ayrı ayrı seçiliyor. Çubuk tek yerden düzenleniyor: bölümler ve hızlı düğmeler sürüklenerek eklenip çıkarılıyor, göz önizlemeyi açıp kapatıyor, diğer monitörlerin basit çubuğunun kendi düzeni var. Google Sans, Inter, Nunito ve JetBrains Mono birlikte geliyor |
| r50 | 2026-12-23 | New layout Dwindle: a new window halves the focused one and nothing else moves. In a grid the third window goes to the side it is put on. The focus follows only a pointer that moves, and floating windows (setups, dialogs) stay above the tiled ones. Tray icons can be hidden or pinned by dragging them in Settings; the tray and the notification panel open where they are on the bar, in the middle as a wide panel. Tray menus (Steam) stay at the pointer. A click on memory opens Task Manager. Open apps and search button share one switch. The Antigravity check no longer starts its updater, its switch is gone | Yeni düzen Dwindle: yeni pencere odaktakini ikiye bölüyor, diğerleri kıpırdamıyor. Izgarada üçüncü pencere konduğu tarafa yerleşiyor. Odak yalnızca hareket eden imleci takip ediyor, yüzen pencereler (kurulumlar, diyaloglar) döşenmişlerin üstünde kalıyor. Tepsi simgeleri ayarlarda sürüklenerek gizleniyor ya da sabitleniyor; tepsi ve bildirim paneli çubukta durdukları yerden açılıyor, ortadayken yatay panel olarak. Tepsi menüleri (Steam) imlecin yanında kalıyor. Belleğe tıklayınca Görev Yöneticisi açılıyor. Açık uygulamalar ve arama düğmesi tek anahtarda. Antigravity ölçümü artık güncelleyicisini başlatmıyor, ayarı kalktı |
| r49 | 2026-12-23 | Changing to another workspace no longer gives the focus to a window on the other display; new windows open on the display and at the place of the pointer, File Explorer before it is visible, also when a program comes back from the tray; a program that sets its own size while starting (Zen, Firefox) is put back into its tile at once, and a tile that stayed too small is corrected | Workspace değiştirince odak artık öbür monitördeki bir pencereye kaymıyor; yeni pencereler farenin olduğu monitörde ve yerde açılıyor, Dosya Gezgini daha görünmeden yerine alınıyor, tepsiden geri açılan programlar da öyle; açılırken kendi boyutunu ayarlayan programlar (Zen, Firefox) hemen yerine geri konuyor, küçük kalan pencere düzeltiliyor |
| r48 | 2026-12-23 | A display that appears after the shell started gets its workspaces in the bar and the right one is marked; a display that comes back shows the workspace it had; Win + drag to another display puts the window beside the ones there (in the middle of a tile they change places) | Kabuk başladıktan sonra gelen monitörün workspace'leri barda çıkıyor ve doğru olan seçili görünüyor; geri gelen monitör önceki workspace'ini açıyor; Win + sürükle ile öbür monitöre bırakılan pencere oradakilerin yanına giriyor (bir pencerenin tam ortasına bırakılırsa yer değiştiriyorlar) |
| r47 | 2026-12-22 | Resizing and moving tiled windows follows the mouse and stops when it is let go. A program that draws slowly no longer collects steps it still has to work off afterwards, and the bar is not redrawn with every step. | Yan yana pencereleri boyutlandırmak ve taşımak fareyi takip ediyor, fare bırakılınca duruyor. Yavaş çizen programda adımlar artık birikmiyor, çubuk her adımda yeniden çizilmiyor. |
| r46 | 2026-12-22 | Prepared for the program Windhawk 2.0 runs such mods in. Focus frames in older windows go away again, a drag whose release was missed ends with the next click, the auto-hide bar no longer locks the work area, a failed settings import leaves nothing behind. The test code is no longer in the mod's file. | Windhawk 2.0'ın bu tür modları çalıştırdığı programa hazırlandı. Eski pencerelerde odak çerçevesi artık siliniyor, bırakma anı kaçan sürükleme bir sonraki tıklamada bitiyor, otomatik gizlenen çubuk çalışma alanını kilitlemiyor, yarım kalan ayar içe aktarma iz bırakmıyor. Test kodu modun dosyasından çıkarıldı. |
| r45 | 2026-12-22 | File Explorer no longer keeps old copies of the mod. Up to r43 every update left one behind in the desktop's Explorer, and turning the mod off and on could crash it. | Dosya Gezgini modun eski kopyalarını artık tutmuyor. r43'e kadar her güncelleme masaüstü Explorer'ında bir kopya bırakıyordu ve modu kapatıp açmak onu çökertebiliyordu. |
| r44 | 2026-12-22 | Answers the store review. The mod leaves open dialogs, menus, File Explorer, Task Manager and Registry Editor cleanly when it is turned off (r43 could crash a program with an open dialog). With all older-window switches off it stays out of other programs. Run keeps its own history, saved lists survive in portable Windhawk, app muting starts empty for new users. | Mağaza incelemesine yanıt. Mod kapatılınca açık pencerelerden, menülerden, Dosya Gezgini, Görev Yöneticisi ve Kayıt Defteri'nden temiz çıkıyor (r43'te açık diyaloğu olan program çökebiliyordu). Eski pencere anahtarlarının hepsi kapalıyken diğer programlara girmiyor. Çalıştır kendi geçmişini tutuyor, listeler taşınabilir Windhawk'ta bozulmuyor, uygulama susturma yeni kullanıcıda boş başlıyor. |
| r43 | 2026-12-22 | Less memory while idle: pictures of windows on hidden workspaces are kept losslessly packed, and the graphics driver gives back what a workspace slide used. Looks and animations are unchanged. | Boştayken daha az bellek: gizli çalışma alanlarındaki pencere resimleri kayıpsız sıkıştırılıyor, ekran kartı sürücüsü geçişte kullandığı belleği geri veriyor. Görünüş ve animasyonlar aynı. |
| r42 | 2026-12-22 | The two Explorer symbol tables moved to where the store's tool can read them. Works the same as r38. | Explorer'ın iki sembol tablosu mağaza aracının okuyabileceği yere taşındı. r38 ile aynı çalışır. |
| r41 | 2026-12-22 | Compiles without warnings, as Windhawk 2.0 requires. Same program as r38. | Windhawk 2.0'ın istediği gibi uyarısız derleniyor. Program r38 ile aynı. |
| r40 | 2026-12-22 | Setting names with a colon are in quotes, as the store requires; three setting descriptions are no longer cut off. Same program as r38. | İki nokta içeren ayar adları mağazanın istediği gibi tırnağa alındı, üç ayar açıklaması artık yarıda kesilmiyor. Program r38 ile aynı. |
| r39 | 2026-12-22 | Same program as r38. The source passes the store's automatic check, and the description has the new pictures and thanks to the mod authors. No need to install it over r38. | r38 ile aynı program. Kaynak, mağazanın otomatik denetiminden geçiyor; açıklamada yeni görüntüler ve mod yazarlarına teşekkür var. r38 üstüne kurman gerekmez. |
| r38 | 2026-12-22 | New logo: the outline of a cat's head replaces the tabby kitten in the bar, on the welcome screen, on the About page and as the window icon. | Yeni logo: çubukta, karşılama ekranında, Hakkında sayfasında ve pencere simgesinde tekir kedinin yerine çizgi kedi başı. |
| r37 | 2026-12-22 | Pebble Classic joined the main mod, one switch turns everything on and off. Compiling takes 41 instead of 51 seconds. With a light theme, the rename box, the chosen folder in the tree and the Task Manager chart are fixed. | Pebble Classic ana moda katıldı, tek düğmeyle hepsi açılıp kapanıyor. Derleme 51 saniyeden 41'e indi. Açık temada yeniden adlandırma kutusu, ağaçtaki seçili yazı ve Görev Yöneticisi grafiği düzeldi. |
| r36 | 2026-12-22 | Text on white boxes in the right-click menu is fixed. Panorama slides towards the chosen window. | Sağ tık menüsündeki beyaz kutulu yazılar düzeldi. Panorama seçilen pencerenin tarafına kayıyor. |
| r35 | 2026-12-22 | Windows' Settings app follows the theme. | Windows'un Ayarlar uygulaması temaya uyuyor. |
| r34 | 2026-12-22 | Emoji panel on Win+. Switches for the older windows. | Win+. ile emoji paneli. Eski pencerelerin aç/kapa düğmeleri. |
| r33 | 2026-12-22 | The search finds files. Problem report on the About page. | Aramada dosya bulma. Hakkında sayfasında sorun raporu. |
| r32 | 2026-12-22 | Smooth Panorama. Games are never tiled. Windows open on the monitor with the pointer. Apps can have a fixed workspace. | Akıcı Panorama. Oyunlar düzene sokulmuyor. Pencereler farenin olduğu monitörde açılıyor. Uygulamaya sabit çalışma alanı. |
| r31 | 2026-12-22 | Our own Alt+Tab screen: like Windows, grid, thumbnails, list, icons, Panorama. | Kendi Alt+Tab ekranımız: Windows gibi, ızgara, küçük resimler, liste, ikonlar, Panorama. |
| r30 | 2026-12-22 | 11 new languages. | 11 yeni dil. |
| r29 | 2026-12-22 | Settings regrouped, with a search. | Ayarlar yeniden gruplandı, ayar araması geldi. |
| r28 | 2026-12-22 | The shortcut list opens in a small window instead of full screen. | Kısayol listesi tam ekran yerine küçük pencerede. |
| r27 | 2026-12-22 | Shortcut list on Win+K. | Win+K ile kısayol listesi. |
| r26 | 2026-12-22 | Shortcuts are set by pressing the keys. Search and workspaces can be separate. Windows can be dragged in the panel. | Kısayollar tuşa basarak atanıyor. Arama ve çalışma alanları ayrılabiliyor. Pencereler panelde sürükleniyor. |
| r25 | 2026-12-22 | Windows no longer overlap on small screens. Maximized windows fill the screen. Settings for moving with the mouse. Compiling takes 56 instead of 90 seconds. | Küçük ekranda pencereler üst üste binmiyor. Büyütülen pencere ekranı kaplıyor. Fareyle taşıma ayarları. Derleme 90 saniyeden 56'ya indi. |
| r24 | 2026-12-22 | Night light no longer turns on by itself, states survive a restart. Choices at the first start. | Gece ışığı kendiliğinden açılmıyor, durumlar yeniden başlatmada korunuyor. İlk açılış seçimleri. |
| r23 | 2026-12-22 | Shortcuts that open apps. The tray opens as a panel or slides out to the left. Gray cat. | Uygulama açan kısayollar. Tepsi için panel ya da sola uzama seçimi. Gri kedi. |
| r22 | 2026-12-22 | The buttons in the notification panel can be moved and resized. | Bildirim panelindeki düğmeler taşınıp boyutlandırılabiliyor. |
| r21 | 2026-12-22 | Panels for Bluetooth, microphone, keep awake and night light. Random theme. Microphone button fixed. | Bluetooth, mikrofon, uyanık tutma ve gece ışığı panelleri. Rastgele tema. Mikrofon düğmesi düzeldi. |
| r20 | 2026-12-22 | Nine resize areas. Dividers no longer get stuck. | Dokuz boyutlandırma bölgesi. Ayırıcılar kilitlenmiyor. |
| r19 | 2026-12-22 | The pointer changes while resizing. | Boyutlandırırken imleç değişiyor. |
| r18 | 2026-12-22 | Do Not Disturb silences apps like Discord. Run panel, hidden icons panel, themed Explorer messages. | Rahatsız Etme'de Discord gibi uygulamalar susuyor. Çalıştır paneli, gizli simgeler paneli, temalı Explorer uyarıları. |
| r17 | 2026-12-22 | Win+mouse no longer opens Start. Notification sound stays off. Several music sources. Session screen on Win+Backspace. | Win+fare Başlat'ı açmıyor. Bildirim sesi susuyor. Birden çok müzik kaynağı. Win+Backspace oturum ekranı. |
| r16 | 2026-12-22 | Windows open without animation. Drop preview and borders use the theme's color. | Pencereler animasyonsuz açılıyor. Bırakma önizlemesi ve kenarlık temanın renginde. |
| r15 | 2026-12-22 | Transparent mode. | Saydam mod. |
| r14 | 2026-12-22 | The copy window follows the theme. | Kopyalama penceresi temada. |
| r13 | 2026-12-22 | Task Manager follows the theme. | Görev Yöneticisi temada. |
| r12 | 2026-12-22 | Classic right-click menu in the theme's colors. | Klasik, temalı sağ tık menüsü. |
| r11 | 2026-12-21 | Folder icons change with the theme. | Klasör ikonları temaya göre değişiyor. |
| r10 | 2026-12-21 | Explorer no longer crashes when it closes. Missing buttons and tab colors fixed. | Explorer kapanırken çökmüyor. Kaybolan düğmeler ve sekme renkleri düzeldi. |
| r9 | 2026-12-21 | Round window buttons and drive bars in Explorer. Gray flash at opening fixed. | Explorer'da yuvarlak pencere düğmeleri ve disk çubukları. Gri açılış giderildi. |
| r8 | 2026-12-21 | Explorer rebuilt with a GNOME Files look. | Explorer baştan yapıldı, GNOME Files görünümü. |
| r7 | 2026-12-21 | Fixed r6 not loading. | r6'nın yüklenmeme hatası giderildi. |
| r6 | 2026-12-21 | Explorer is drawn in a new way. Did not load, do not install. | Explorer çizimi değişti. Yüklenmedi, kurma. |
| r5 | 2026-12-21 | First try at Explorer. | İlk Explorer denemesi. |
| r4 | 2026-12-21 | The bar can sit on any edge and hide itself. Seven window layouts. Profiles can be saved to a file. | Çubuk dört kenara konabiliyor, kendini gizleyebiliyor. Yedi pencere düzeni. Profilleri dosyaya kaydetme. |
| r3 | 2026-12-20 | Switch for replacing Start, welcome screen, Simple and Advanced settings. | Başlat'ın yerine geçme düğmesi, karşılama ekranı, Simple ve Advanced ayarlar. |
| r2 | 2026-12-20 | The bar stays out of the way while taking a screenshot. | Ekran alıntısı sırasında çubuk araya girmiyor. |
| r1 | 2026-12-20 | First version named Pebble Shell. Submitted to the Windhawk store. | Pebble Shell adıyla ilk sürüm. Windhawk mağazasına başvuru. |

## Pebble Classic (r1 – r3)

A separate mod until it joined Pebble Shell in r37. / r37'de Pebble Shell'e katılana kadar ayrı bir moddu.

| Version | Date | English | Türkçe |
| --- | --- | --- | --- |
| r3 | 2026-12-22 | Registry Editor opens in at most 1.3 seconds instead of 9.5. Windhawk's tray menu is themed as well. | Kayıt Defteri 9,5 saniye yerine en çok 1,3 saniyede açılıyor. Windhawk'ın tepsi menüsü de temaya alındı. |
| r2 | 2026-12-22 | New Registry Editor design. Properties pages and Control Panel fixed. | Yeni Kayıt Defteri tasarımı. Özellikler sekmeleri ve Denetim Masası düzeldi. |
| r1 | 2026-12-22 | Message boxes, right-click menus, Open and Save, Control Panel and older tools follow the theme. | Mesaj kutuları, sağ tık menüleri, Dosya Aç/Kaydet, Denetim Masası ve eski araçlar temada. |

## GPT Winpulse Shell (1.0 – 1.8.3)

The earlier name of Pebble Shell. / Pebble Shell'in önceki adı.

| Version | Date | English | Türkçe |
| --- | --- | --- | --- |
| 1.8.3 | 2026-12-20 | AI usage panel in English. | AI kullanım paneli İngilizce. |
| 1.8.2 | 2026-12-20 | Pressing Win alone opens the workspaces. | Win'e tek başına basınca çalışma alanları açılıyor. |
| 1.8.1 | 2026-12-20 | Separate scale for bar and panels. In Floating mode windows stay where Windows left them. | Çubuk ve panel ölçeği ayrı ayarlanıyor. Floating'de pencereler Windows'un bıraktığı yerde. |
| 1.8.0 | 2026-12-20 | Groups in the bar can be dragged into a new order. Microphone and music buttons fixed. | Çubuktaki gruplar sürüklenip sıralanıyor. Mikrofon ve müzik düğmeleri düzeldi. |
| 1.7.1 | 2026-12-20 | Usage rings for Codex, Claude and Antigravity in the bar. | Çubukta Codex, Claude ve Antigravity kullanım halkaları. |
| 1.7.0 | 2026-12-20 | Taskbar for minimized windows in Floating mode. | Floating modunda küçültülen pencereler için görev çubuğu. |
| 1.6.0 | 2026-12-20 | Do Not Disturb, shortcut buttons, clipboard history, calculator, timer next to the clock. | Rahatsız Etme, kısayol düğmeleri, pano geçmişi, hesap makinesi, saatin yanında zamanlayıcı. |
| 1.5.7 | 2026-12-20 | Ctrl+wheel changes the speaker. The bar no longer disappears. Only one "Uninstall". | Ctrl+tekerlek hoparlör değiştiriyor. Çubuk kaybolmuyor. Tek "Uninstall". |
| 1.5.6 | 2026-12-20 | Windows no longer jump to another monitor. Floating behaves like Windows. Replies only for WhatsApp. | Pencereler monitör değiştirmiyor. Floating, Windows gibi davranıyor. Yanıt yalnızca WhatsApp'ta. |
| 1.5.5 | 2026-12-20 | Selecting, copying and a cursor in text fields. Saving settings and drifting windows fixed. | Metin kutularında seçme, kopyalama, imleç. Ayar kaydı ve pencere kayması düzeldi. |
| 1.5.4 | 2026-12-20 | Fast switching with Win+1/Win+2 no longer misses keys. | Hızlı Win+1/Win+2 geçişinde tuş kaçmıyor. |
| 1.5.3 | 2026-12-20 | Choice between Tiling and Floating. No shrinking animation when switching. | Tiling/Floating seçimi. Geçişte küçülme animasyonu kalktı. |
| 1.5.2 | 2026-12-20 | Brightness slider and broken characters fixed. | Parlaklık kaydırıcısı ve bozuk karakterler düzeldi. |
| 1.5.1 | 2026-12-20 | Notifications can be swiped away. Audio device can be chosen in the panel. Has broken characters, use 1.5.2. | Bildirimleri kaydırarak silme. Panelden ses aygıtı seçme. Karakterleri bozuk, yerine 1.5.2. |
| 1.5.0 | 2026-12-17 | The window manager (Tiling) joined the same mod. | Pencere yöneticisi (Tiling) aynı moda katıldı. |
| 1.4.12 | 2026-12-17 | Setting for the size of notification cards. | Bildirim kartı boyutu ayarı. |
| 1.4.11 | 2026-12-17 | Choice of the main monitor, simple bar on the others. | Ana monitör seçimi, diğer monitörlerde sade çubuk. |
| 1.4.10 | 2026-12-17 | All notifications of one person are swiped together. | Bir kişinin bütün bildirimleri birlikte kaydırılıyor. |
| 1.4.9 | 2026-12-17 | Replies find the right notification. | Yanıtta doğru bildirimi bulma. |
| 1.4.8 | 2026-12-17 | Replies from the panel, grouping by person, WhatsApp icon. | Panelden yanıt, kişiye göre gruplama, WhatsApp simgesi. |
| 1.4.7 | 2026-12-17 | App icons, pictures of people, notification history. | Uygulama simgeleri, kişi resimleri, bildirim geçmişi. |
| 1.4.6 | 2026-12-17 | The real cause of the bar crashing was found and fixed. | Çubuğun çökmesinin gerçek nedeni bulundu ve giderildi. |
| 1.4.5 | 2026-12-17 | Crash log added. The crash remained. | Çökme kaydı eklendi. Çökme sürüyordu. |
| 1.4.4 | 2026-12-17 | First try at the crash, did not solve it. | Çökme için ilk deneme, çözmedi. |
| 1.4.3 | 2026-12-17 | Finds the app of notifications without a name. The bar crashed. | Adı eksik bildirimlerin uygulamasını bulma. Çubuk çöküyordu. |
| 1.4.2 | 2026-12-17 | Notifications are grouped by app. ¹ | Bildirimler uygulamaya göre gruplanıyor. ¹ |
| 1.4.1 | 2026-12-17 | Clear messages about the result of a reply. ¹ | Yanıt sonucu için açıklayıcı iletiler. ¹ |
| 1.4.0 | 2026-12-17 | Notification cards joined the main mod. ¹ | Bildirim kartları ana moda katıldı. ¹ |
| 1.3.0 | 2026-12-17 | Choice of the corner for notifications, cards take their colors from the shell. ¹ | Bildirimlerin köşesi seçiliyor, kartlar renkleri kabuktan alıyor. ¹ |
| 1.2.1 | 2026-12-17 | Outline of the modern bar fixed. ¹ | Modern çubuğun kenar çizgisi düzeldi. ¹ |
| 1.2.0 | 2026-12-17 | Screenshot, color picker and theme buttons can be turned off one by one. ¹ | Ekran görüntüsü, renk seçici ve tema düğmeleri ayrı ayrı kapatılabiliyor. ¹ |
| 1.1.0 | 2026-12-17 | Tray icons can be dragged and pinned. ¹ | Tepsi simgelerini sürükleyip sabitleme. ¹ |
| 1.0.0 | 2026-12-17 | First version named GPT Winpulse Shell. | GPT Winpulse Shell adıyla ilk sürüm. |

¹ No written note existed; the description comes from comparing the sources. / Yazılı notu yoktu; açıklama kaynaklar karşılaştırılarak çıkarıldı.

The notification mod of those days joined the main mod in 1.4.0. / O günlerin ayrı bildirim modu 1.4.0'da ana moda katıldı.

## illogical winpulse, Windowsland (v1.1 – v2.0)

How the project began: only a window manager at first. / Projenin başlangıcı: önce yalnızca pencere yöneticisiydi.

| Version | Date | English | Türkçe |
| --- | --- | --- | --- |
| Shell 2.0.0 | 2026-12-17 | First form of the illogical impulse shell: top bar, notification panel, overview, session screen, settings. | illogical impulse kabuğunun ilk hali: üst çubuk, bildirim paneli, genel görünüm, oturum ekranı, ayarlar. |
| Dots 1.1.0 | 2026-12-17 | Music and calendar panels, color picker, theme settings. Later replaced by Shell 2.0.0. | Müzik ve takvim panelleri, renk seçici, tema ayarları. Sonra Shell 2.0.0'a bırakıldı. |
| Dots 1.0.0 | 2026-12-17 | The first bar, drawn by a separate program. | Ayrı bir programla çizilen ilk çubuk. |
| 1.11.7 | 2026-12-17 | Tray icons made available to the shell. | Tepsi simgeleri kabuğa açıldı. |
| 1.11.6 | 2026-12-17 | Link to the shell. External programs removed. | Kabukla bağlantı. Dış programlar kaldırıldı. |
| 1.11.5 | 2026-12-17 | Renamed to illogical winpulse. | Adı illogical winpulse oldu. |
| 1.11.4 | 2026-12-17 | Opening animation can be turned off, minimum window sizes. | Açılış animasyonunu kapatma, en küçük pencere boyutları. |
| 1.11.3 | 2026-12-17 | Animation curves. | Animasyon eğrileri. |
| 1.11.2 | 2026-12-17 | English and Turkish interface. | İngilizce ve Türkçe arayüz. |
| 1.11.1 | 2026-12-17 | Settings panel on Win+I. | Win+I ayar paneli. |
| 1.11.0 | 2026-12-17 | Send a window to a scratchpad. | Pencereyi geçici alana gönderme (scratchpad). |
| 1.10.1 | 2026-12-17 | Drop preview with round corners. | Yuvarlak köşeli bırakma önizlemesi. |
| 1.10.0 | 2026-12-17 | Smart drag and drop, swapping between monitors. | Akıllı sürükle bırak, monitörler arası takas. |
| 1.9.1 | 2026-12-17 | Animations follow the speed of the monitor. | Animasyonlar monitörün hızına uyuyor. |
| 1.9.0 | 2026-12-17 | Opening and closing animations. | Açılış ve kapanış animasyonları. |
| 1.8.3 | 2026-12-17 | Start no longer opens at the end of a drag. | Sürükleme sonunda Başlat açılmıyor. |
| 1.8.2 | 2026-12-17 | Dragging through a helper program. Removed later. | Yardımcı programla sürükleme. Sonra kaldırıldı. |
| 1.8.1 | 2026-12-17 | Floating windows leave no gaps. | Floating pencereler boşluk bırakmıyor. |
| 1.8.0 | 2026-12-17 | Recognizes windows of a fixed size, fills the gap while dragging. | Sabit boyutlu pencereleri tanıma, sürüklerken boşluğu doldurma. |
| 1.7.0 | 2026-12-17 | Monitor lists. Apps keep their own full screen. | Monitör listeleri. Uygulamaların kendi tam ekranı korunuyor. |
| 1.6.2 | 2026-12-17 | The preview stays until the real window is ready. | Geçişte önizleme pencere hazır olana kadar kalıyor. |
| 1.6.1 | 2026-12-17 | Interim version of the transitions. | Geçişlerin ara sürümü. |
| 1.6.0 | 2026-12-17 | Workspace transitions run on the graphics card. | Çalışma alanı geçişleri ekran kartında. |
| 1.5.0 | 2026-12-17 | Window edges fixed during transitions. | Geçişte pencere sınırları düzeldi. |
| 1.4.1 | 2026-12-17 | The transition window is drawn differently. | Geçiş penceresinin çizimi değişti. |
| 1.4.0 | 2026-12-16 | Sliding workspace transition, live resizing. | Kayan çalışma alanı geçişi, canlı boyutlandırma. |
| 1.3.0 | 2026-12-16 | A new window goes where the pointer is. | Yeni pencere imlecin olduğu yere yerleşiyor. |
| 1.2.0 | 2026-12-16 | Full screen, monitor indicator, moving and resizing with the mouse. | Tam ekran, monitör göstergesi, fareyle taşıma ve boyutlandırma. |
| 1.1.0 | 2026-12-13 | First archived version: tree layout, ready-made layouts, window rules. | İlk arşiv: ağaç düzeni, hazır yerleşimler, pencere kuralları. |
