<div align="center">

# IoT Pet Feeder

**ESP32 ile ağırlık kontrollü akıllı mama kabı**

Blynk üzerinden porsiyonu seçin. ESP32, her kapak hareketinden sonra kabı tartarak eklenen mama miktarını ölçer.

[Kurulum](#kurulum) · [Devre](#devre) · [Blynk](#blynk) · [Kalibrasyon](#kalibrasyon) · [Kaynak kodu](firmware/PetFeeder/PetFeeder.ino)

</div>

<p align="center">
  <a href="docs/images/prototype.svg"><img src="docs/images/prototype.svg" width="32%" alt="Hazne, mama kabı ve gövdenin genel görünümü"></a>
  <a href="docs/images/hopper.svg"><img src="docs/images/hopper.svg" width="32%" alt="Kuru mama dolu huni ve kabın üstten görünümü"></a>
  <a href="docs/images/scale.svg"><img src="docs/images/scale.svg" width="32%" alt="Kabın altındaki 5 kg yük hücresi ve tartım platformu"></a>
  <br>
  <sub>Prototip &nbsp; · &nbsp; Mama haznesi &nbsp; · &nbsp; Tartım platformu</sub>
</p>

Bu prototipi **Nesnelerin İnterneti** dersi kapsamında ekip olarak geliştirdik. Blynk panelinden veya seri porttan tek seferlik bir porsiyon isteyebilir, kapta kalan mamayı ve gün içindeki tahmini tüketimi izleyebilirsiniz.

## Porsiyon nasıl ölçülür?

Örneğin kapta **35 g** mama varken **20 g** seçerseniz sistem kaba yaklaşık **20 g daha** eklemeyi hedefler. Başlangıç ağırlığını her ölçümden çıkararak ne kadar mama döküldüğünü hesaplar.

1. **Tartım** — ESP32, HX711 üzerinden 10 ölçümün ortalamasını alır. İlk tartım başarısız olursa kapak açılmaz.
2. **Dağıtım** — SG90 kapağı 0° konumundan 50° konumuna getirir. Kapak 600 ms açık kalır. Kalan miktar, her açılışta dökülen ortalama miktarın iki katının altına indiğinde bu süre 300 ms’ye düşer.
3. **Kontrol** — Kapak kapandıktan 500 ms sonra sistem 5 ölçümün ortalamasını alır. Eklenen miktar hedefin 1 g altına ulaştığında veya bu eşiği geçtiğinde dağıtım biter.
4. **Kayıt** — Ölçülen porsiyon ve günlük toplam Blynk’e gönderilir. Kap ağırlığı dağıtım dışında 30 saniyede bir güncellenir.

> **Ölçüm sınırı** — 1 g, durdurma eşiğidir. Tek açılışta birden fazla mama tanesi düşebildiği için gerçek porsiyon hedefi aşabilir.

## Devre

[![ESP32, HX711, 5 kg yük hücresi ve SG90 servo bağlantı şeması](docs/images/wiring.svg)](docs/images/wiring.svg)

> [!CAUTION]
> Şemadaki kırmızı servo besleme hattı VN pinine gidiyor gibi görünüyor. [Espressif’in pin tablosunda](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html#header-block) VN, GPIO 39 girişidir. **Servonun kırmızı kablosunu 5 V beslemeye bağlayın.** GPIO veya VN pinini besleme için kullanmayın. Servo için ayrı bir 5 V kaynak kullanıyorsanız kaynağın GND ucunu ESP32’nin GND ucuna bağlayın.

| Bileşen | Uç | Bağlantı |
| --- | --- | --- |
| HX711 | DT / DOUT | ESP32 GPIO 32 |
| HX711 | SCK | ESP32 GPIO 33 |
| HX711 | VCC / GND | ESP32 3V3 / GND |
| Yük hücresi (5 kg) | Kırmızı / siyah | HX711 E+ / E− |
| Yük hücresi (5 kg) | Beyaz / yeşil | HX711 A− / A+ |
| SG90 | Turuncu (sinyal) | ESP32 GPIO 13 |
| SG90 | Kırmızı / kahverengi | 5 V / GND |

<details>
<summary><strong>Montaj fotoğrafı</strong> — Huni, servo ve boş kap</summary>

<p align="center">
  <img src="docs/images/assembly.svg" width="300" alt="Prototip içinde huninin altına yerleştirilmiş servo ve önündeki boş kap">
</p>

Kap tartım platformuna oturmalıdır. Huni veya gövde kaba temas ederse ağırlığın bir kısmı yük hücresine aktarılmayabilir.

</details>

## Kurulum

1. Arduino IDE’de **ESP32 Dev Module** kartını seçin. Aşağıdaki tabloda derlemede kullanılan sürümler yer alıyor.
2. [Blynk](#blynk) bölümündeki sanal pinlerle bir şablon oluşturun ve bu şablondan bir cihaz ekleyin.
3. [`firmware/PetFeeder`](firmware/PetFeeder) klasöründeki [`secrets.h.example`](firmware/PetFeeder/secrets.h.example) dosyasını aynı klasöre `secrets.h` adıyla kopyalayın. Şablon kimliğini, şablon adını, cihaz anahtarını ve 2,4 GHz Wi-Fi bilgilerini girin. `secrets.h` Git kapsamı dışındadır.
4. [`PetFeeder.ino`](firmware/PetFeeder/PetFeeder.ino) dosyasını açın, kartın bağlı olduğu portu seçin ve yazılımı yükleyin.
5. Seri Monitör’ü **115200 baud** ve **yeni satır** ayarıyla açın. [Kalibrasyonu](#kalibrasyon) kontrol ettikten sonra hazneyi doldurun. İlk deneme için `20` gönderin veya Blynk’te 20 g seçip **Mama Ver** düğmesine basın.

| Arduino bileşeni | Sürüm | İşlev |
| --- | --- | --- |
| esp32 by Espressif Systems | 3.3.12 | Kart desteği, Wi-Fi ve saat |
| Blynk | 1.4.0 | Uzaktan komut ve ölçüm aktarımı |
| ESP32Servo | 6.0.0 | Kapak hareketi |
| HX711 Arduino Library (Bogdan Necula) | 0.7.5 | Yük hücresi okumaları |

`HX711.h` için birden fazla kütüphane bulunuyorsa **HX711 Arduino Library** seçildiğini kontrol edin. Kod bu kütüphanedeki `wait_ready_timeout()` ve `get_offset()` işlevlerini kullanır.

## Blynk

| Pin | Veri tipi | Paneldeki işlev |
| --- | --- | --- |
| `V0` | Integer · 0–1 | **Mama Ver** düğmesi, Push modu |
| `V1` | Integer · 1–300 | Eklenecek mama (g), başlangıç değeri 20 |
| `V2` | Double | Kaptaki mama (g) |
| `V3` | Double | Son dağıtımda eklenen miktar (g) |
| `V4` | Double | Günlük tahmini tüketim (g) |
| `V7` | String | Sistem durumu |
| `V8` | Double | Gün boyunca verilen mama (g) |
| `V9` | Double | Dakikalık tüketim grafiği (g), yalnızca tüketim varsa |
| `V10` | String | Saat bilgisiyle son işlem veya hata mesajı |

**Boş hazne uyarısı** için Blynk şablonuna `hazne_bos` kodlu bir olay ekleyin. Sekizinci açılış sonunda toplam artış 1 g’ın altındaysa cihaz bu olayı gönderir ve dağıtımı durdurur. Her dağıtım en fazla 60 açılışla sınırlıdır.

**Tüketim hesabı** son referans ağırlığına göre 1 g’dan büyük ve 300 g’dan küçük azalmaları toplar. Kabın yerinden oynatılması da bu hesaba yansıyabilir. Cihaz, ağdan aldığı saate göre gün değiştiğinde (UTC+3) günlük sayaçları sıfırlar. Sayaçlar bellekte tutulduğu için yeniden başlatmada da sıfırlanır.

## Kalibrasyon

Cihaz açılışta otomatik dara almaz. Böylece kapta kalan mama, yeniden başlatma sonrasında da tartıma dahil olur. Bu prototipte `BOS_OFFSET = 590775` ve `KALIBRASYON = -420.07` kullanıldı.

Farklı bir montajda boş kabın ham ölçümünü `BOS_OFFSET` olarak kaydedin. Ardından kaba ağırlığını bildiğiniz bir nesne yerleştirin. Ham değerleri almak için `agirlikOku()` içinde `terazi.read_average(ornek)` satırından sonra geçici olarak `Serial.println(ham);` ekleyebilirsiniz.

```text
KALIBRASYON = (yüklü ham ölçüm - boş ham ölçüm) / bilinen ağırlık (g)
```

Yeni sabitleri yükleyip boş kabı ve bilinen ağırlığı tekrar kontrol edin. Ekranda mutlak değeri 1,5 g’ın altındaki ölçümler sıfır görünür. Hassas kontrol için seri porttaki ölçülen değeri kullanın.
