# HƯỚNG DẪN KẾT NỐI MICRO, SOUND CARD VÀ OBS LIVESTREAM

Tài liệu này hướng dẫn cách thiết lập phần cứng để đạt **độ trễ cực thấp (Low Latency)**, âm thanh trong trẻo và không bị hú/rè khi sử dụng **PITA AI VOICE STUDIO** trên Windows 10/11.

---

## 1. Kết nối Micro USB (Cắm trực tiếp vào máy tính)
1. Cắm micro USB vào cổng USB 2.0/3.0 trực tiếp trên bo mạch chủ (tránh dùng hub USB chia cổng không có nguồn phụ).
2. Cắm tai nghe kiểm âm vào giắc 3.5mm của micro USB (nếu có) hoặc giắc tai nghe của máy tính.
3. Mở **PITA AI VOICE STUDIO** → Tab **VST3 Plugin & Thiết Bị**:
   - **Audio device type:** Chọn **Windows Audio (Low Latency Mode)** hoặc **WASAPI**.
   - **Input:** Chọn tên Micro USB của bạn.
   - **Output:** Chọn tai nghe kiểm âm.
   - **Sample rate:** `48000 Hz`.
   - **Audio buffer size:** `128 samples` (2.67 ms) hoặc `256 samples` (5.33 ms).
4. **Lưu ý chống hú & vọng tiếng:** Luôn đeo tai nghe khi bật nút **Nghe Kiểm Âm (Monitor)**. Không bật "Listen to this device" trong Windows Sound Settings để tránh nghe hai tiếng bị trễ.

---

## 2. Kết nối Micro Thu Âm XLR + Sound Card / Audio Interface
*(Áp dụng cho Focusrite Scarlett, Steinberg UR, Audient iD, Icon Upod Pro, Sound Card K10/V8, v.v.)*

1. Cài đặt driver chính hãng (ASIO driver) của Sound Card trên Windows 10/11 trước khi mở phần mềm.
2. Cắm micro condenser vào cổng **Input 1 (XLR)** của Sound Card và bật nguồn **+48V Phantom Power** (nếu dùng micro condenser; micro dynamic không cần +48V).
3. Cắm tai nghe kiểm âm vào cổng **Phones** trên Sound Card.
4. Vặn núm **Gain Input 1** trên Sound Card sao cho khi hát to nhất, đồng hồ **Micro Vào** trên PITA AI VOICE STUDIO đạt khoảng `-12 dBFS` đến `-6 dBFS` (không chạm `0 dBFS`).
5. Nếu Sound Card có nút **Direct Monitor**, hãy **TẮT (OFF)** nút này để bạn chỉ nghe giọng đã qua xử lý AutoTune & Reverb của PITA AI VOICE STUDIO (tránh bị dội 2 giọng khô + vang cùng lúc).
6. Trong Tab **VST3 Plugin & Thiết Bị**:
   - Chọn **ASIO** (nếu biên dịch có ASIO SDK và thiết bị hỗ trợ) hoặc **Windows Audio (Exclusive Mode / Low Latency)**.
   - Đặt Buffer Size: `64` – `128 samples` để đạt độ trễ khứ hồi dưới ~14 ms.

---

## 3. Cấu hình Xuất Âm Thanh cho OBS Studio & Livestream
1. Bật nút **OBS / Livestream** trên thanh Header của PITA AI VOICE STUDIO (bộ giới hạn chuẩn phát sóng `-1.0 dBFS` và tối ưu độ rộng stereo sẽ được kích hoạt).
2. Để đưa âm thanh đã xử lý từ PITA AI VOICE STUDIO vào OBS Studio:
   - **Cách 1 (Khuyên dùng với Sound Card có Loopback):** Chọn đầu ra của PITA là kênh Loopback của Sound Card; trong OBS chọn *Audio Input Capture* từ kênh Loopback đó.
   - **Cách 2 (Dùng thiết bị cáp âm thanh ảo miễn phí VB-Cable):**
     1. Cài đặt **VB-Audio Virtual Cable** trên Windows.
     2. Trong PITA AI VOICE STUDIO (Tab 5), chọn **Output** là `CABLE Input (VB-Audio Virtual Cable)`.
     3. Trong OBS Studio → *Settings → Audio → Mic/Auxiliary Audio*, chọn `CABLE Output (VB-Audio Virtual Cable)`.
     4. Để vừa nghe kiểm âm vừa phát OBS, bật tính năng *Listen* hoặc dùng VoiceMeeter / Sound Card Loopback.
3. Trong OBS Studio, **tắt** các filter Noise Suppression mặc định của OBS trên nguồn thu từ PITA để tránh lọc chồng làm méo tiếng hát (PITA đã tích hợp sẵn bộ lọc ồn + De-Esser + Limiter phòng thu).
