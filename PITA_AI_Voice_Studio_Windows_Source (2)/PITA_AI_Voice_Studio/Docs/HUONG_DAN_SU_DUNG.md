# HƯỚNG DẪN CÀI ĐẶT VÀ SỬ DỤNG PITA AI VOICE STUDIO

Chào mừng bạn đến với **PITA AI VOICE STUDIO** — phần mềm xử lý giọng hát AI thời gian thực, thu âm đa track và hát live chuyên nghiệp dành cho Windows 10 và Windows 11 (x64).

---

## 1. Yêu cầu hệ thống
- **Hệ điều hành:** Windows 10 (64-bit, bản 1809 trở lên) hoặc Windows 11.
- **CPU:** Intel Core i5 / AMD Ryzen 5 trở lên (hỗ trợ xử lý đa luồng, hoạt động 100% ngoại tuyến không cần Internet).
- **RAM:** Tối thiểu 4 GB (khuyến nghị 8 GB khi nạp thêm nhiều plugin VST3 ngoài).
- **Thiết bị âm thanh:** Micro USB, Micro XLR qua Sound Card / Audio Interface, tai nghe kiểm âm.

---

## 2. Hướng dẫn cài đặt 1-Click (Giải nén -> Nhấp đúp là tự cài, tự mở & tự kết nối Sound Card)
1. Giải nén file **`PITA_AI_Voice_Studio_1Click_Windows.zip`** (hoặc thư mục mã nguồn `PITA_AI_Voice_Studio`).
2. Nhấp đúp chuột vào **`CAI_DAT_VA_MO_NGAY.bat`** (hoặc file **`PITA_AI_Voice_Studio_Setup_v1.0.0.exe`**).
3. Hệ thống sẽ **tự động cài đặt** phần mềm, bộ Preset mẫu và tài liệu vào máy tính, tạo sẵn biểu tượng ngoài **Desktop**, rồi **tự động mở ứng dụng**.
4. Ngay khi mở lên, phần mềm **tự động quét và kết nối Sound Card / Micro thu âm** (ưu tiên *ASIO → WASAPI Low Latency*) và bật sẵn chế độ **Nghe Kiểm Âm**, bạn chỉ cần đeo tai nghe vào là hát được ngay. (Nếu mới cắm thêm Sound Card sau khi mở, nhấn nút **Tự Kết Nối Sound Card** trên thanh Header).

### Biên dịch từ mã nguồn trên Windows:
- Cài đặt **Visual Studio 2022** (chọn workload *Desktop development with C++*), **CMake 3.22+**, và **Inno Setup 6**.
- Mở Command Prompt tại thư mục `PITA_AI_Voice_Studio` và chạy:
  ```bat
  Installer\build_windows.bat
  ```
- Script sẽ tự động tải JUCE 8.0.4, biên dịch bản Release x64, chạy kiểm thử `PitaDspTests`, và đóng gói file cài đặt `.exe` trong `Installer\Output\`.
- *(Tùy chọn ASIO SDK)*: Nếu bạn có Steinberg ASIO SDK, cấu hình thêm `-DPITA_ENABLE_ASIO=ON -DPITA_ASIO_SDK_DIR="C:\ASIOSDK"` khi gọi `cmake`.

---

## 3. Làm quen với Giao diện
- **Thanh Header trên cùng:**
  - Logo thương hiệu **PITA AI VOICE STUDIO**.
  - **Tắt Mic (Mute):** Ngắt tín hiệu micro ngay lập tức.
  - **Nghe Kiểm Âm (Monitor):** Bật/tắt nghe giọng đã xử lý qua tai nghe.
  - **THU ÂM (REC):** Bắt đầu/dừng thu âm trực tiếp vào Track đang được chọn Arm.
  - **OBS / Livestream:** Kích hoạt chuẩn đầu ra `-1.0 dBFS` an toàn phát sóng và tối ưu tương thích stereo/mono cho điện thoại người xem.
  - **Chế độ Sáng / Tối:** Chuyển đổi nhanh giao diện Dark Studio (Đen – Tím Neon – Xanh Điện Tử) và Light Studio.
- **Màn hình Sóng Âm 3D (Real-time 3D Waveform):** Hiển thị chuyển động sóng âm đa lớp theo thời gian thực kèm đồng hồ nhận diện cao độ (`AI Pitch`), độ trễ xử lý (`ms`) và tải CPU DSP (`%`).

---

## 4. Hướng dẫn sử dụng các Tab chức năng

### Tab 1: Hát Live & Giọng AI
1. Chọn nhanh 1 trong 7 cấu hình giọng AI tối ưu sẵn:
   - *Giọng nam trầm*, *Giọng nam sáng*, *Giọng nữ trong trẻo*, *Giọng nữ dày*, *Giọng hát phòng thu*, *Giọng hát live*, *Giọng karaoke chuyên nghiệp*.
2. Điều chỉnh 3 núm xoay riêng biệt: **Âm Lượng Micro**, **Âm Lượng Nhạc Nền**, **Master**.
3. Nhấn **Chọn Nhạc Nền (MP3/WAV)** để nạp beat, sau đó nhấn **Phát Nhạc** để hát live theo beat.

### Tab 2: AI AutoTune & Bộ Xử Lý
- **Real-time AutoTune:** Bật công tắc, chọn đúng **Tone / Key** và **Âm giai (Major / Minor / Ngũ cung)** của bài hát.
  - *Tốc độ bắt nốt (Retune Speed):* 0–15 ms cho hiệu ứng hiện đại rõ nét; 25–50 ms cho giọng tự nhiên.
  - *Độ tự nhiên (Naturalness):* Giữ lại độ rung giọng (vibrato) và luyến láy của người hát.
  - *Pitch Shift / Formant Shift:* Đổi tông giọng hoặc độ dày/thanh của âm sắc theo thời gian thực.
- **Chuỗi làm sạch & định hình giọng:** Noise Reduction (lọc ồn quạt/nền), De-Esser (giảm chói chữ S/X/Ch), Làm Đẹp Giọng, Compressor, 5-Band EQ, và Limiter chống rè/anti-clipping.

### Tab 3: Hiệu Ứng & Preset
- Tinh chỉnh trực tiếp **Studio / Hall / Karaoke Reverb**, **Echo**, **Stereo Delay**, **Chorus**, **Flanger**, **Vocal Doubler**, và các macro màu giọng (**Bass Boost**, **Treble**, **Warm Voice**, **Bright Voice**, **Deep Voice**).
- Nhấn **Tải Preset (.pitapreset)** để mở 8 bộ preset mẫu trong thư mục `Presets/`, hoặc **Lưu Preset Mới** để lưu cấu hình yêu thích của riêng bạn.

### Tab 4: Phòng Thu & Xuất File
- Thu nhiều track riêng biệt (Giọng chính, Giọng bè, Nhạc nền).
- Bấm trực tiếp lên đoạn thu trên Timeline để chọn hoặc kéo di chuyển vị trí:
  - **Cắt Đoạn Tại Playhead:** Chia đôi đoạn thu tại vạch hồng.
  - **Ghép Với Đoạn Kế:** Ghép nối liền mạch 2 đoạn thu kèm crossfade chống nổ.
  - **Áp Dụng FX Cho Đoạn Chọn:** Gắn cấu hình AutoTune/Reverb riêng cho từng câu hát (ví dụ: đoạn điệp khúc vang rộng hơn đoạn verse).
  - **Nghe Thử Bản Phối:** Phát lại toàn bộ bản thu đa track với đầy đủ hiệu ứng.
- **Lưu Dự Án / Mở Dự Án:** Lưu toàn bộ track âm thanh WAV gốc và cấu hình hiệu ứng để chỉnh sửa lại bất kỳ lúc nào.
- **Xuất File Âm Thanh:** Chọn định dạng (**WAV 24-bit / 16-bit / 32-bit Float**, **MP3 128–320 kbps**) và chế độ xuất (**Bản phối đầy đủ**, **Chỉ giọng hát đã xử lý AI**, hoặc **Chỉ giọng thu mộc**).

### Tab 5: VST3 Plugin & Thiết Bị
- Nhấn **Quét Plugin VST3** để tìm các plugin VST3 cài trên Windows (`C:\Program Files\Common Files\VST3`), sau đó nạp tối đa 4 plugin nối tiếp và mở giao diện chỉnh riêng từng plugin.
- Chọn thiết bị **Input / Output**, driver **WASAPI (Low Latency)** hoặc **ASIO**, tần số mẫu **48000 Hz** và kích thước buffer **128 hoặc 256 samples** ở khung bên phải.
