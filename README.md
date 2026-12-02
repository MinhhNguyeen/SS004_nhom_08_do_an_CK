# 🎮 Tetris Console (C++ OOP)

Trò chơi **Tetris** kinh điển chạy trên Windows Console, được xây dựng bằng **C++** theo mô hình **Lập trình Hướng đối tượng (OOP)**, áp dụng **tính đa hình (Polymorphism)** cho cơ chế xoay khối cùng nhiều tính năng hỗ trợ trải nghiệm chơi.

---

## ✨ Tính năng nổi bật

- **Kiến trúc OOP & Đa hình:**
  - Lớp cơ sở trừu tượng `Blocks` định nghĩa giao diện chung (`rotate()`, `clone()`, `getCell()`).
  - 7 lớp khối kế thừa (`BlockI`, `BlockO`, `BlockT`, `BlockS`, `BlockZ`, `BlockJ`, `BlockL`) tự cài đặt cơ chế xoay riêng:
    - `BlockI`: xoay ma trận `4×4`.
    - `BlockO`: không xoay.
    - `BlockT`, `BlockS`, `BlockZ`, `BlockJ`, `BlockL`: xoay ma trận `3×3`.
  - Sử dụng Factory `createBlock()` và con trỏ đa hình `Blocks*` để quản lý khối đang rơi.
- **Ghost Piece (Bóng khối rơi):** Tự động tính toán và hiển thị vị trí dự kiến khối sẽ chạm đáy (`getGhostY()`), giúp căn chỉnh chính xác hơn.
- **Xem trước khối kế tiếp (Next Block Preview):** Hiển thị khối tiếp theo ngay trên bảng thông tin bên cạnh.
- **Tính điểm & Thống kê:** Theo dõi `Điểm`, `Số hàng đã xóa` và `Trạng thái` (`Đang chạy` / `Tạm dừng` / `Thua`).
- **Tạm dừng, Game Over & Chơi lại:** Hỗ trợ tạm dừng/tiếp tục, phát hiện `GAME OVER` khi không thể sinh khối mới và bắt đầu ván mới sau khi game over.
- **Hiệu ứng âm thanh:** Âm báo khi xoay/khóa khối, xóa hàng và game over.
- **Tăng tốc độ theo tiến độ:** Tốc độ rơi ban đầu `500ms`, giảm `50ms` cho mỗi hàng xóa được (tối đa `150ms`).
- **Giao diện Console mượt mà:** Hỗ trợ UTF-8 (`SetConsoleOutputCP(65001)`), ẩn con trỏ nhấp nháy, vẽ lại khung hình tại chỗ và tự khôi phục console khi thoát.

---

## 🕹️ Điều khiển

| Phím | Chức năng |
| :--- | :--- |
| `←` hoặc `A` | Di chuyển sang trái |
| `→` hoặc `D` | Di chuyển sang phải |
| `↓` hoặc `S` / `X` | Rơi nhanh xuống dưới |
| `↑` hoặc `W` | Xoay khối 90° theo chiều kim đồng hồ |
| `P` | Tạm dừng / Tiếp tục |
| `N` hoặc `Enter` (sau Game Over) | Bắt đầu ván mới |
| `Q` | Thoát trò chơi (cả ở màn hình Game Over) |

---

## 🛠️ Yêu cầu & Cài đặt

- **Hệ điều hành:** Windows (sử dụng `<windows.h>` và `<conio.h>`).
- **Trình biên dịch:** `g++` (hỗ trợ C++17 trở lên) hoặc MSVC.

### Biên dịch và chạy bằng `g++`

```powershell
g++ -std=c++17 Tetris.cpp -o Tetris.exe -pthread
.\Tetris.exe
```

---

## 🏗️ Cấu trúc lớp (OOP)

```text
Blocks (abstract)
 ├── BlockI   (rotate 4x4)
 ├── BlockO   (no-op)
 ├── BlockT   (rotate 3x3)
 ├── BlockS   (rotate 3x3)
 ├── BlockZ   (rotate 3x3)
 ├── BlockJ   (rotate 3x3)
 └── BlockL   (rotate 3x3)
```

---

## 📄 Giấy phép

Dự án phục vụ mục đích học tập môn học (SS004).
