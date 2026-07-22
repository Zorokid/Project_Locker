# Tủ Locker 3 ngăn — ESP32 web local

Tủ khóa đồ 3 ngăn điều khiển bằng ESP32. ESP32 tự phát WiFi và host 1 trang web;
điện thoại hoặc máy tính vào bấm nút để thuê / mở / trả tủ. **Không cần app,
không Firebase, không internet.** (Bản đồ chơi — không tính tiền.)

## File trong repo
- `locker_esp32.ino` — code nạp cho ESP32 (Arduino IDE).
- `so_do_noi_day.txt` — sơ đồ nối dây: nguồn, chân GPIO, relay, diode, reed.
- `huong_dan.txt` — hướng dẫn nạp code + cách dùng.

## Chạy nhanh
1. Arduino IDE → cài board **ESP32 Dev Module** → mở `locker_esp32.ino` → Upload.
2. Cấp nguồn → ESP32 phát WiFi tên **`TU_LOCKER`** (mật khẩu `12345678`).
3. Điện thoại/máy tính vào WiFi đó → mở trình duyệt → gõ **`192.168.4.1`**.
4. Bấm nút (căn giữa màn hình) để Thuê / Mở lấy đồ / Kết thúc thuê.

Khi thuê, tủ cấp một **mã mở tủ 4 số** — phải nhập đúng mã mới mở lại hoặc kết
thúc thuê được, nên người khác không mở tủ của bạn được.

## Trang admin
`http://192.168.4.1:8080` — đăng nhập `admin` / `admin123` (đổi trong code).
Mở/đóng bất kỳ tủ nào, dùng khi người thuê **quên mã**. Bấm "Đóng tủ + reset"
là tủ về trạng thái trống cho người khác thuê.

Chi tiết phần cứng và cách chỉnh xem `so_do_noi_day.txt` và `huong_dan.txt`.

## Phần cứng chính
ESP32 DevKit · 3× khóa điện 12V (solenoid) · 3× reed switch · module 4-relay 5V ·
LM2596 (12V→5V) · adapter 12V/3A · diode flyback 1N4007 · cầu chì · LED + trở.
