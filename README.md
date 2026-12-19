# IT Hackathon 2026 (HCMIU) – Xếp rập vải tối ưu (Nesting) · C++17

Chương trình xếp **càng nhiều bộ rập hoàn chỉnh càng tốt** lên tấm vải **6000 × 1500 mm**:
được xoay tự do, **không lật**, các mảnh **cách nhau ≥ 1 mm**, nằm gọn trong vải.
Mục tiêu: tối đa số bộ **n** ⇔ tối thiểu diện tích vải thừa **WA = L·W − n·A_bộ**.

![Kết quả xếp set_000002](docs/img/layout_set_000002.png)

## 1. Kết quả (dữ liệu huấn luyện, 20 giây/file, 2 luồng)

| File | Mảnh/bộ | Chặn trên n | **n đạt được** | Vải sử dụng | Hợp lệ |
|---|---|---|---|---|---|
| set_000000 | 12 | 35 | **28** | 78,1 % | ✅ |
| set_000001 | 19 | 28 | **22** | 78,1 % | ✅ |
| set_000002 | 26 | 32 | **27** | 84,1 % | ✅ |
| set_000100 | 28 | 21 | **16** | 76,1 % | ✅ |
| set_000250 | 27 | 42 | **34** | 80,9 % | ✅ |
| set_000500 | 28 | 12 | **9** | 70,0 % | ✅ |
| set_000600 | 22 | 37 | **30** | 80,9 % | ✅ |
| set_000749 | 34 | 42 | **35** | 82,0 % | ✅ |
| set_000900 | 31 | 20 | **16** | 78,2 % | ✅ |
| set_000999 | 18 | 24 | **18** | 73,0 % | ✅ |

*Chặn trên = diện tích vải ÷ diện tích 1 bộ (lấp kín 100 %, không thể đạt với mảnh cong và khe 1 mm).
100 % kết quả qua bộ kiểm tra độc lập (sai số 1e-6 như BTC).*

## 2. Tổng quan: vấn đề → thuật toán đã dùng

| # | Vấn đề cần giải | Thuật toán / kỹ thuật | Code |
|---|---|---|---|
| 1 | **Khe ≥ 1 mm không bao giờ bị vi phạm** (1 lỗi ⇒ n = 0) | Nới mỗi mảnh 0,5 mm + 0,002 mm (*dilation*) và **raster bảo thủ**: ô được tô nếu ô vuông chạm hình đã nới (tính chính xác khoảng cách ô vuông – cạnh, *Liang–Barsky*) | `raster.cpp` |
| 2 | Kiểm tra va chạm thật nhanh | **Lưới bitset** (64 ô/1 lệnh máy), tìm ô trống bằng `ctz`, **nhảy qua vùng đã chiếm** thay vì thử từng ô | `raster.cpp` – `Grid` |
| 3 | Chọn vị trí đặt mảnh | **Bottom-Left Fill**: chỗ trái nhất rồi thấp nhất; quét hàng thô → tinh chỉnh → trượt xuống | `raster.cpp` – `findLeftmost` |
| 4 | Mảnh lõm, mảnh nhỏ lọt vào chỗ lõm | Mặt nạ lưu **từng đoạn ngang (span)** của mỗi hàng → giữ nguyên phần lõm | `raster.cpp` |
| 5 | Xoay mảnh | Thử các góc 0/90/180/270° (tùy chọn: góc hộp bao nhỏ nhất bằng **bao lồi + rotating calipers**); chọn góc theo điểm `x + α·rộng` | `packer.cpp`, `geometry.hpp` |
| 6 | Thứ tự xếp | **Tham lam**: mảnh diện tích lớn trước | `packer.cpp` |
| 7 | Tìm số bộ n | **Chặn trên diện tích + tìm kiếm nhị phân** trên n | `packer.cpp` – `solve` |
| 8 | Tăng n (n+1, n+2…) | **Squeaky Wheel Optimization**: mảnh không vừa được ưu tiên xếp sớm hơn ở lần sau; nhiễu ngẫu nhiên; **đa luồng** | `packer.cpp` – `improveWorker` |
| 9 | Các bộ giống hệt nhau | **Ô mẫu tuần hoàn**: xếp m bộ thành 1 khối bằng **tìm kiếm cục bộ** (đổi chỗ / chèn / đảo đoạn, leo đồi), tính **chu kỳ lồng nhau nhỏ nhất** giữa 2 khối (hợp các khoảng dịch bị cấm), lặp khối dọc tấm vải rồi lấp chỗ trống | `searchTile`, `minPeriod`, `assembleTile` |
| 10 | Giới hạn 2 phút; hòa WA thì nhanh hơn thắng | **Ngân sách thời gian** + **dừng sớm** khi n = chặn trên | `packer.cpp` |
| 11 | Sai số số thực (BTC cho phép 1e-6) | Tính đỉnh **trực tiếp từ đỉnh gốc** bằng phép quay + tịnh tiến (double), **giữ thứ tự đỉnh**, in 10 chữ số thập phân | `toPlacements`, `problem.cpp` |
| 12 | Hình tròn | Raster theo khoảng cách ô – tâm; xuất **tâm chính xác** | `raster.cpp` |
| 13 | Lớp bảo vệ cuối cùng trước khi ghi file | **Kiểm tra lại bằng hình học chính xác** mọi cặp mảnh; bộ nào nghi ngờ thì bỏ cả bộ | `packer.cpp` + `validator.cpp` |
| 14 | Tự kiểm tra như BTC | **Khớp phép biến đổi cứng** (trung bình đỉnh + quay số phức), khoảng cách **đoạn – đoạn**, **điểm trong đa giác**, **chia ô không gian** để chỉ xét cặp gần nhau | `validator.cpp` |
| 15 | Xem kết quả | Xuất **SVG** và **khung hình từng bước** | `svg.cpp` |
| 16 | Đọc JSON không cần thư viện | Bộ phân tích **đệ quy xuống (recursive descent)** | `json.hpp` |

## 3. Luồng chạy

```
input.json
   │ đọc đề (json.hpp, problem.cpp)
   ▼
Chuẩn bị mảnh: xoay các góc → nới 0,5 mm → raster bảo thủ (mặt nạ)
   ▼
Pha 1: chặn trên n_max = L·W / A_bộ  →  tìm nhị phân n bằng Bottom-Left Fill tham lam
   ▼
Pha 2 (đa luồng, tới hết thời gian):
   ├─ Squeaky Wheel: thử n+1 trên cả tấm vải
   └─ Ô mẫu tuần hoàn: m bộ / khối, lặp dọc tấm vải
   ▼
Kiểm tra hình học chính xác (bỏ bộ lỗi)  →  output.json (+ ảnh SVG)
```

## 4. Cài đặt và chạy

### Cách A – GitHub Codespaces (không cần cài gì)
Trang repo → nút **Code** → tab **Codespaces** → **Create codespace on main** → trong Terminal:

```bash
make
./nester samples/example_statement.json out.json --time 10 --svg out.svg
./validate samples/example_statement.json out.json
```

### Cách B – Windows (MSYS2)
Cài https://www.msys2.org → mở **MSYS2 UCRT64**:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc make
cd /d/duong-dan/it-hackathon-2026-nesting
make
./nester.exe samples/example_statement.json out.json --time 10 --svg out.svg
```

### Cách C – Linux / macOS
```bash
make            # hoặc: cmake -S . -B build && cmake --build build
```

### Chạy với dữ liệu thật của BTC
```bash
bash scripts/get_dataset.sh data                                   # tải 1000 đề mẫu
./nester data/train/set_000000.json out0.json --time 60 --svg out0.svg --frames frames
./validate data/train/set_000000.json out0.json
bash scripts/run_all.sh data/train results 30 10                   # 10 file × 30 s → results/summary.csv
```

Mở `out0.svg` bằng Chrome để xem tấm vải; thư mục `frames/` chứa các ảnh từng bước xếp.

## 5. Tham số dòng lệnh

```
nester [input.json] [output.json] [tùy chọn]        (không có file = đọc stdin, ghi stdout)
  -t, --time GIÂY    thời gian tối đa (mặc định 60; giới hạn cuộc thi 120)
  --res MM           kích thước ô lưới (mặc định 1.0; 0.5 = khít hơn, chậm hơn)
  --rot K            K góc xoay chia đều (mặc định 4 → 0/90/180/270)
  --minrect          thêm góc của hộp bao nhỏ nhất
  --threads N        số luồng (mặc định min(4, số nhân))
  --seed S           hạt giống ngẫu nhiên
  --svg FILE         ảnh kết quả
  --frames THƯ_MỤC   ảnh từng bước (--nframes N)
  -q                 không in tiến trình

validate input.json output.json [--quiet]          mã thoát 0 = HỢP LỆ, 1 = VI PHẠM
```

## 6. Định dạng dữ liệu

Input (của BTC): `L`, `W`, `pieces[]` gồm `id`, `quantity`, `vertices` (ngược chiều kim đồng hồ) hoặc `radius`.

Output:
```json
{"placements": [
  {"set_id": 1, "piece_id": "R1", "vertices": [[0.0000000000,0.0000000000], ...]},
  {"set_id": 1, "piece_id": "C1", "center": [260.0000000000, 50.0000000000]}
]}
```

## 7. Cấu trúc thư mục

```
include/   json.hpp geometry.hpp problem.hpp raster.hpp packer.hpp validator.hpp svg.hpp
src/       problem.cpp raster.cpp packer.cpp validator.cpp svg.cpp main.cpp validate_main.cpp
samples/   example_statement.json (ví dụ trong đề)  sample_circles_concave.json (tròn + lõm)
scripts/   get_dataset.sh  run_all.sh  bench.sh
docs/      REPORT.md (phân tích đề + thể lệ)  ALGORITHM.md  RESULTS.md  GIT_GUIDE.md  AI_USAGE.md
.github/workflows/ci.yml   (mỗi lần push: build → giải → kiểm tra → bảng kết quả)
```

## 8. Tuân thủ thể lệ

- Chỉ xuất **bộ hoàn chỉnh**; khe ≥ 1 mm được đảm bảo hai lớp (raster bảo thủ + kiểm tra chính xác).
- **Không** nhận diện file test, **không** truy cập mạng khi chạy; mọi thứ tính từ input.
- Không dùng thư viện ngoài; toàn bộ thuật toán do đội cài đặt.
- Có sử dụng công cụ AI → đã khai báo trong [docs/AI_USAGE.md](docs/AI_USAGE.md).

## 9. Hướng phát triển

1. Ghép cặp mảnh giống nhau xoay 180° thành khối gần chữ nhật (tăng 5–15 % độ vuông).
2. Ép sát bằng hình học chính xác sau khi xếp trên lưới (lấy lại ~1 mm mỗi chỗ tiếp xúc).
3. Lưới 0,5 mm, thêm góc xoay nhỏ (±2…10°).
4. Tìm kiếm giảm chồng lấn (cho phép chồng lấn tạm thời rồi gỡ dần).

## 10. Giấy phép

MIT – xem [LICENSE](LICENSE).
