<p align="center">
  <img src="assets/logo.png" width="128" alt="VN File Renamer Logo" />
</p>

# VN File Renamer

Phần mềm đổi tên **file và thư mục** hàng loạt viết bằng **C++ / Win32 API thuần** (static CRT `/MT`, không cần cài .NET Framework hay Visual C++ Redistributable).

## Giao diện ứng dụng

![Giao diện VN File Renamer](assets/screenshot.png)

## Tương thích hệ điều hành

- **Windows 11 / Windows 10 / Windows 8.1 / Windows 8** (32-bit & 64-bit)
- **Windows 7 / Windows Server 2008 R2** (32-bit & 64-bit)
- **Windows Server 2008 / Windows Vista** (32-bit & 64-bit — kể cả máy sạch chưa cài .NET Framework)

> **Khuyên dùng:** `bin\RenameFile.exe` (bản 32-bit x86) chạy được trên **tất cả** các bản Windows 32-bit và 64-bit từ Server 2008 / Win 7 đến Win 11. Nếu cần bản 64-bit thuần, dùng `bin\RenameFile_x64.exe`.

## Tính năng chính

1. **Bỏ dấu tiếng Việt**:
   - Hỗ trợ đầy đủ cả bảng mã Unicode dựng sẵn (**NFC**) và tổ hợp (**NFD** — thường gặp khi tải file từ macOS / Google Drive), bao gồm `đ`/`Đ` và toàn bộ nguyên âm có dấu.
2. **Bỏ kí tự đặc biệt**:
   - Loại bỏ kí tự đặc biệt, dấu câu, khoảng trắng thừa.
   - Tùy chọn kí tự thay thế: **Gạch dưới (`_`)**, **Gạch ngang (`-`)**, **Khoảng trắng (` `)** hoặc **Xóa bỏ (nối liền)**.
   - Tự động tránh tên cấm của Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1–9`, `LPT1–9`).
3. **Chọn chữ in hoa / thường**:
   - Giữ nguyên
   - `chữ thường (lowercase)`
   - `CHỮ IN HOA (UPPERCASE)`
   - `Viết Hoa Từng Từ (Title Case)`
   - `Viết hoa đầu câu (Sentence case)`
   - Tùy chọn riêng: **Đuôi file chữ thường** (thư mục không bị tách đuôi dù tên có dấu chấm như `v1.2.3`).
4. **Rút gọn tên**:
   - Tùy chỉnh độ dài tối đa (áp dụng cho phần tên gốc, **luôn giữ nguyên đuôi file**).
   - 3 kiểu rút gọn:
     - *Cắt cuối (ưu tiên nguyên từ)*
     - *Cắt cuối (đúng số kí tự)*
     - *Giữ phần đầu & cuối* (tiện giữ lại ngày tháng / mã số ở cuối tên).
5. **An toàn & Tiện lợi**:
   - **Xem trước trực quan (Live Preview)** với phân màu trạng thái và checkbox chọn lọc từng mục.
   - **Kéo thả (Drag & Drop)** trực tiếp thư mục hoặc nhiều file vào cửa sổ phần mềm.
   - **Bao gồm thư mục con (đệ quy)**: đổi tên từ cấp sâu nhất trở ra để không lỗi đường dẫn.
   - **Tự động xử lý trùng tên**: tự gắn hậu tố `_1`, `_2`, ... ngay ở màn hình xem trước.
   - **Đổi tên chỉ khác hoa/thường trên Windows (NTFS/SMB)**: xử lý an toàn qua 2 bước.
   - **Hỗ trợ đường dẫn dài (> 260 kí tự)** thông qua `\\?\`.
   - **Hoàn tác (Undo)**: khôi phục nguyên trạng tên cũ của đợt đổi tên gần nhất chỉ bằng 1 nút bấm.

## Cấu trúc mã nguồn

- `bin\RenameFile.exe` — File chạy trực tiếp (32-bit, tương thích mọi Windows từ Server 2008 / Win 7 đến Win 11).
- `bin\RenameFile_x64.exe` — File chạy trực tiếp (64-bit).
- `src\renamer.h`, `src\renamer.cpp` — Lõi xử lý đổi tên, quét thư mục, xử lý trùng tên và hoàn tác.
- `src\main.cpp` — Giao diện Win32 thuần (DPI-aware, Common Controls v6, Drag & Drop).
- `src\app.manifest`, `src\app.rc`, `src\app.ico` — Manifest giao diện Windows hiện đại, icon ứng dụng đa độ phân giải (`16×16` đến `256×256`) và thông tin tương thích OS.
- `assets\logo.png` — Logo PNG nền trong suốt độ phân giải cao (`512×512`).
- `assets\screenshot.png` — Ảnh chụp màn hình giao diện ứng dụng.
- `tests\test_renamer.cpp` — Bộ kiểm thử tự động (unit test + test thực tế trên ổ đĩa).
- `build.bat` — Script tự động biên dịch lại cả 2 bản x86 và x64 bằng MSVC Build Tools.

## Tự biên dịch lại (nếu cần)

Chạy lệnh sau tại thư mục dự án (yêu cầu đã cài Visual Studio hoặc Build Tools for Visual Studio):

```bat
build.bat
```

## Tác giả

- Email: `hophuonglam@outlook.com`
