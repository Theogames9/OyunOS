# OyunOS

Windows kimi istifadə olunan, oyunları özü tənzimləyən sistem. Bazası Bazzite-dir (Fedora Linux).
"OyunOS" müvəqqəti addır.

**Vəziyyət:** ilk layihə, real oyun kompüterində hələ sınanmayıb.

## Linux Mint: addım-addım

Hər qutunun sağındakı düymə ilə kopyala, terminalda **Ctrl + Shift + V** ilə yapışdır, **Enter** bas.

**1.** Lazımi proqramlar (parol yazanda görünmür):

```bash
sudo apt update && sudo apt install -y git curl
```

**2.** Claude Code:

```bash
curl -fsSL https://claude.ai/install.sh | bash
```

**3.** Terminalı bağla, yenidən aç. Layihəni yüklə:

```bash
git clone https://github.com/Theogames9/OyunOS.git
```

**4.** Claude-u aç:

```bash
cd ~/OyunOS && claude
```

**5.** Claude-a bunu yaz:

```text
README-ni oxu. Bu kompüterdə Linux Mint 21.3 və GT 420 var. Driver Manager axtarışda donur. Kartı və drayveri yoxla, nvidia-driver-390-ı qurmağıma kömək et, sonra install.sh ilə oyun kitabxanasını qurub sına. Azərbaycanca və qısa yaz.
```

**6.** Kompüter yenidən başlayandan sonra həmin söhbətə qayıtmaq:

```bash
cd ~/OyunOS && claude --continue
```

NVIDIA drayverini Claude-suz qurmaq (yalnız GT 400/500 kimi köhnə kartlar):

```bash
sudo apt install nvidia-driver-390
```

## Quraşdırmaq (Bazzite, Linux Mint, Ubuntu)

Hazır Linux-da terminalı aç və yaz (sudo yazma):

    curl -fsSL https://raw.githubusercontent.com/Theogames9/OyunOS/main/install.sh | bash

Masaüstündə **Oyun Kitabxanası** yaranır. Yeniləmək üçün eyni əmri təkrar et.

- **Yüklə** oyunu arxa fonda yükləyir, bitəndə **Oyna** çıxır. Proqramı bağlasan da yükləmə davam edir.
- Pulsuz oyunlar Flathub-dan və rəsmi torrentdən, Steam, Epic və GOG oyunları öz hesabından gəlir.
- Öz PS1 və PS2 disklərinin nüsxəsini `Games/PlayStation/PS1` və `PS2` qovluğuna at.
  PS2 üçün konsolunun BIOS faylı `Games/PlayStation/BIOS` qovluğunda olmalıdır.
- Hər oyunun yanında son ölçülmüş FPS görünür.

### Vulkan-ı olmayan köhnə kartlar (məsələn GT 420)

Quraşdırıcı bunu özü görür və `glscale` alətini qurur. Linux oyunlarını kiçik ölçüdə çəkdirib
FSR 1-in EASU filtri ilə böyüdür, ölçünü oyun vaxtı FPS-ə görə seçir. Windows oyunları Wine ilə
açılır, onlarda ekran ölçüsü hər açılışdan sonra ölçülən FPS-ə görə dəyişir.
DLSS və kadr generasiyası bu kartlarda yoxdur.

# Ayrıca sistem image-i (sınaq)

Aşağıdakı ISO yolu hazırda işləmir, yuxarıdakı quraşdırıcıdan istifadə et.

## Tələblər

- UEFI ilə açılan kompüter (köhnə Legacy BIOS dəstəklənmir)
- 4 nüvəli 2 GHz prosessor, 8 GB RAM
- Ən azı 16 GB fləşkart, internet

## Hansı variant?

| Videokart | Variant |
|---|---|
| AMD, Intel | `oyunos` |
| NVIDIA GTX 16xx, bütün RTX | `oyunos-nvidia` |
| NVIDIA GTX 900 / 1000 | `oyunos-nvidia-old` |
| NVIDIA GTX 700 və əvvəlki çoxu | dəstəklənmir |

## ISO-nu yığmaq (bir dəfə)

1. GitHub-da açıq (public) repo yarat və bu qovluğu `main` budağına yüklə.
2. **Actions → Build system image** yaşıl olana qədər gözlə.
3. GitHub profilində **Packages** bölməsində seçdiyin variantı **public** et. Yoxsa sistem yenilənə bilməz.
4. **Actions → Build USB installer (ISO) → Run workflow**, variantını seç.
5. Bitəndə ISO-nu həmin səhifənin altından yüklə və zip-dən çıxar.

Başqalarına paylaşmazdan əvvəl `SIGNING_SECRET` açarını əlavə et ki, sistem imzalansın
([təlimat](https://github.com/ublue-os/image-template#step-2a-creating-a-cosign-key)).
Repoda 60 gün dəyişiklik olmasa GitHub həftəlik yığmanı dayandıra bilər; Actions səhifəsindən yenidən aç.

## Fləşkartdan quraşdırmaq

1. Vacib fayllarını başqa yerə köçür. Fləşkart tam silinir, diski seçəndə ordakı hər şey də silinə bilər.
2. ISO-nu Rufus ilə fləşkarta yaz (soruşsa, **DD Image** rejimini seç).
3. Fləşkartı tax, kompüteri yenidən başlat, boot menyusunu aç (adətən F12, F11, F9 və ya Esc) və USB-ni seç.
4. Dili, diski, istifadəçi adı və parolu seç, **Begin Installation** bas.
5. Bitəndə fləşkartı çıxar, yenidən başlat.
6. Secure Boot açıqdırsa, terminalda `ujust enroll-secure-boot-key` yaz və ekrandakı addımları tamamla.
7. İnternetə qoş. Brauzer, Heroic (Epic), qBittorrent və qalan proqramlar özü yüklənir.

## Windows-da olan → burada olan

| Windows | OyunOS |
|---|---|
| Start, tapşırıq paneli, bildirişlər | KDE Plasma, mərkəzdə Start |
| File Explorer (Win+E) | Dolphin |
| Settings (Win+I) | System Settings |
| Task Manager (Ctrl+Shift+Esc) | System Monitor |
| Microsoft Store | Bazaar |
| Edge | Firefox |
| Snipping Tool (Win+Shift+S) | Spectacle |
| Mübadilə buferi tarixçəsi (Win+V) | Klipper |
| Paint, Photos, Calculator | KolourPaint, Gwenview, KCalc |
| Clock, Weather, Camera, Recorder | KClock, KWeather, Kamoso, KRecorder |
| Media Player, Movies | Elisa, Haruna |
| Office, PDF, Mail | ONLYOFFICE, Okular, Thunderbird |
| Solitaire | KPatience |
| Phone Link | KDE Connect |
| Windows Update | avtomatik yeniləmə, köhnə versiyaya qayıtmaq olur |
| BitLocker | LUKS (quraşdırmada seçilir) |
| `.exe`, `.msi` | iki kliklə açılır (Proton) |
| Steam, Epic, torrent | Steam, Heroic, qBittorrent |

Olmayanlar: Microsoft Office-in özü, Adobe proqramları, Xbox Game Pass-ın yerli tətbiqi,
Windows drayverləri və kernel anti-cheat tələb edən oyunlar (Valorant, Fortnite və s.).

## Oyun Optimizasiyası necə işləyir

Oyunun mənbəyi fərq etmir. Hər oyun `oyun-optimizer` vasitəsilə açılır:

1. Videokarta görə başlanğıc profil seçir (zəif kart 30 FPS, qalanları 60).
2. Oyunu daha kiçik ölçüdə işlədib FSR ilə ekrana böyüdür, FPS-i 60 və ya 30-da saxlayır.
3. İlk 90 saniyədən sonra FPS, yük və temperaturu ölçür.
4. Oyun bağlananda profili düzəldir. Dəyişiklik **növbəti açılışda** işləyir, adətən 1-3 açılışa oturur.
5. Ehtiyat varsa keyfiyyəti qaldırır, prosessor zəifdirsə əbəs yerə keyfiyyəti salmır.
6. Kart 87°C və yuxarı olsa, FPS hədəfini azaldır.

Oyun daxilindəki kölgə, tekstura kimi ayarları yalnız Unreal Engine oyunlarında dəyişir
(əvvəlki faylın nüsxəsi `.oyunbak` adı ilə qalır). RTX kartda DLSS-i yeniləyir, amma oyunda
anti-cheat görsə toxunmur.

Yeni Steam/Epic oyunu alətə launcher bağlı olanda qoşulur (5 dəqiqədə bir yoxlanılır).

    oyun-optimizer status        # profillər
    oyun-optimizer off <profil>  # bu oyuna qarışma
    oyun-optimizer reset <profil>

**Kadr generasiyası:** Steam-dən Lossless Scaling alınıbsa və `ujust get-lsfg install` işlədilibsə,
sabit 30 FPS alınan oyunlar 60-a çıxarılır. Anti-cheat olan oyunlarda işə düşmür.

## Sınaq

    python -m unittest discover -s tests

Quruluşun əsası: [ublue-os/image-template](https://github.com/ublue-os/image-template) (Apache-2.0).
