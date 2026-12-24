# Sim's Studio trên mạch CYD (ESP32-2432S028R)

Đây là bản chuyển của game Tamagotchi (Sim's Studio: nuôi Sim Chan và phòng stream của cô ấy) từ mạch Waveshare ESP32-S3 AMOLED 1.75" sang mạch
"Cheap Yellow Display" màn 2.8" 320×240.

Chạy được trên 2 loại mạch:
- **Guition JC2432W328**: cổng USB-C, có công tắc pin SW1, chip màn hình ST7789. Đây là cấu hình mặc định.
- **Sunton ESP32-2432S028R** (CYD gốc): chip màn hình ILI9341. Cần đổi `CYD_PANEL` và `CYD_INVERT` trong `config.h`.

Loại cảm ứng (điện trở XPT2046 hay điện dung CST816) được tự nhận khi khởi động. Serial Monitor (115200) sẽ in ra dòng `touch: ...`.

- Logic game được giữ nguyên: `pet.cpp` và `study.cpp` không sửa dòng nào.
- Giao diện được làm lại cho màn chữ nhật. Có 5 trang chuyển bằng thanh tab ở dưới: Thống kê, Nhà, Studio, Học, Cài đặt.
  Trang Studio là phòng stream: mỗi phiên tập trung (pomodoro) là một buổi stream, mang về fan, superchat, thư fan và raid.
- Sprite, nhân vật và 4 hình phòng được thu nhỏ sẵn trong flash (khoảng 0,9 MB), nên không cần PSRAM.

## 1. Cài đặt một lần

### Cách A: Arduino IDE 2

1. Vào **Boards Manager**, cài **esp32 by Espressif**, phiên bản **3.3.x**. Bản 3.0/3.1 không biên dịch được thư viện GFX đi kèm.
2. Vào **File → Preferences → Sketchbook location** và trỏ tới một thư mục có chứa thư mục `libraries`.
   Copy 3 thứ từ `esp-tamagochi/libs/` vào đó:
   - `lvgl`
   - `GFX_Library_for_Arduino`
   - `lv_conf.h` và `lv_assert_hook.h`, đặt cạnh thư mục `lvgl`, tức là ngay trong `libraries/`.

   Cách khác: dùng arduino-cli (cách B), không cần copy gì.
3. Mở `cyd_tamagotchi/cyd_tamagotchi.ino`.
4. Chọn các mục trong menu **Tools**:
   - Board: **ESP32 Dev Module**
   - Partition Scheme: **Huge APP (3MB No OTA/1MB SPIFFS)**. Bắt buộc, nếu không sẽ báo "Sketch too big".
   - Upload Speed: 921600. Nếu nạp lỗi thì hạ xuống 460800.
   - Port: `/dev/cu.usbserial-xxxx` hoặc `/dev/cu.wchusbserial-xxxx`
5. Bấm **Upload**.

### Cách B: arduino-cli (Terminal trên Mac)

```bash
brew install arduino-cli
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.5
```

Sau đó, trong thư mục `esp-tamagochi`, cắm mạch rồi chạy:

```bash
./tools/flash_cyd.sh            # tự tìm cổng USB, biên dịch và nạp
./tools/flash_cyd.sh monitor    # nạp xong thì mở Serial Monitor
```

## 2. Tìm cổng USB

Cắm cáp USB-C rồi chạy `ls /dev/cu.*`. Cổng của mạch thường tên `cu.usbserial-…` hoặc `cu.wchusbserial-…`.

Nếu không thấy cổng nào:

- Thử một cáp khác. Nhiều cáp USB-C chỉ có dây sạc, không truyền dữ liệu.
- Cài driver **CH340** (tìm "CH34x macOS driver" trên trang của WCH).

Nếu nạp báo "Failed to connect":

1. Giữ nút **BOOT**.
2. Nhấn rồi nhả nút **RST**.
3. Nhả **BOOT**, rồi nạp lại.

## 3. Lần chạy đầu tiên

1. **Hiệu chỉnh cảm ứng.** Màn hình hiện dấu **+** đỏ. Dùng bút chạm đúng tâm, lần lượt 2 điểm. Muốn hiệu chỉnh lại thì
   giữ BOOT trong lúc bấm RST, hoặc vào Cài đặt → *Calibrate touch*.
2. **Đặt giờ.** CYD không có pin giữ giờ. Có 2 cách:
   - Vào Cài đặt, chỉnh *Hour* và *Minute*.
   - Điền WiFi vào `config.h` (`WIFI_SSID`, `WIFI_PASS`). Mạch sẽ tự lấy giờ qua internet mỗi lần khởi động, múi giờ UTC+7.

## 4. Nếu màn hình hiển thị sai

Các tùy chọn sau nằm trong `config.h`. Sửa xong thì nạp lại.

| Hiện tượng | Cách sửa |
|---|---|
| Màn trắng hoặc nhiễu, đèn nền vẫn sáng | Đổi `CYD_PANEL` sang loại còn lại (`CYD_PANEL_ILI9341` hoặc `CYD_PANEL_ST7789`) |
| Màu bị đảo (nền đen thành trắng) | Đổi `CYD_INVERT` từ 0 sang 1, hoặc ngược lại |
| Hình bị lộn ngược | Đổi `CYD_ROTATION` từ 1 sang 3 |
| Hình bị nhiễu hoặc sọc | Hạ `CYD_SPI_HZ` xuống `27000000` |
| Chạm bị lệch | Chạy *Calibrate touch* |
| Không có tiếng | Cắm loa 8Ω vào cổng **P4** (SPEAK). Chỉnh `CYD_SOUND_VOLUME` để đổi âm lượng. |

## 5. Khác biệt so với bản AMOLED

| Bản gốc (ESP32-S3) | Bản CYD |
|---|---|
| Vuốt qua lại giữa 5 trang | Bấm tab ở dưới màn hình |
| Lắc mạch (cảm biến IMU) | Bấm nút **BOOT**, hoặc chạm vào máy trong game *Gacha*. Khi có raid ở trang Studio: chạm vào Sim hoặc băng thông báo. |
| Đồng hồ RTC có pin | Lấy giờ qua WiFi (NTP) hoặc đặt tay. Khi mất điện, đồng hồ dừng. |
| Hiển thị % pin (AXP2101) | Không có |
| Ngủ sâu / tắt nguồn | Màn tự tắt sau thời gian chờ (chỉnh trong Cài đặt). Khi đang học, màn chỉ tối đi. |
| Chip âm thanh ES8311 | Tiếng bíp qua loa P4 (GPIO26) |
| Không có | Đèn LED RGB ở mặt sau nháy đỏ khi Sim cần chăm, nháy xanh khi đang giờ nghỉ |

- Nhân vật pixel, phòng khách / phòng ngủ và phòng stream (lên sóng, superchat, raid, thư fan, cửa hàng) đã được port sang CYD,
  nhưng mới chỉ biên dịch được, chưa chạy thử trên mạch thật.
