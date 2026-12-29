<p align="center">
  <img src="assets/logo.png" width="116" alt="Logo VN File Renamer" />
</p>

<h1 align="center">VN File Renamer</h1>

<p align="center">
  <strong>Phần mềm đổi tên tệp và thư mục hàng loạt dành cho người Việt</strong><br/>
  Chạy độc lập 1 tệp duy nhất (~466 KB) — Không cần cài đặt .NET Framework hay Visual C++ Runtime
</p>

<p align="center">
  <a href="https://github.com/phuonglam505/vn-file-renamer/releases/latest">
    <img src="https://img.shields.io/github/v/release/phuonglam505/vn-file-renamer?label=Phi%C3%AAn%20b%E1%BA%A3n&color=0078D4&style=flat-square" alt="Phiên bản mới nhất" />
  </a>
  <img src="https://img.shields.io/badge/H%E1%BB%87%20%C4%91i%E1%BB%81u%20h%C3%A0nh-Win%207%20%7C%20Server%202008%20%7C%20Win%2011-00A4EF?style=flat-square" alt="Hệ điều hành hỗ trợ" />
  <img src="https://img.shields.io/badge/C%C3%B4ng%20ngh%E1%BB%87-C%2B%2B%20Win32%20Thu%E1%BA%A7n-1E40AF?style=flat-square" alt="C++ Win32 Thuần" />
  <img src="https://img.shields.io/badge/Ch%E1%BA%A1y%20ngay-Portable%201%20t%E1%BB%87p-10B981?style=flat-square" alt="Portable" />
</p>

<p align="center">
  <img src="assets/screenshot.png" alt="Giao diện phần mềm VN File Renamer" width="100%" />
</p>

---

## Tải về sử dụng ngay

Tải trực tiếp tại trang **[Phát hành (Releases)](https://github.com/phuonglam505/vn-file-renamer/releases/latest)** — chỉ cần tải về và nhấp đúp để chạy, không cần cài đặt:

| Phiên bản | Tải trực tiếp (Luôn mới nhất) | Dung lượng | Tương thích |
| :--- | :--- | :---: | :--- |
| **Bản phổ thông 32-bit** *(Khuyên dùng)* | [RenameFile.exe](https://github.com/phuonglam505/vn-file-renamer/releases/latest/download/RenameFile.exe) | ~466 KB | **Tất cả Windows 32-bit & 64-bit** từ Windows Server 2008, Windows 7 đến Windows 10/11 |
| **Bản 64-bit thuần** | [RenameFile_x64.exe](https://github.com/phuonglam505/vn-file-renamer/releases/latest/download/RenameFile_x64.exe) | ~550 KB | Windows Server 2008 x64, Windows 7 x64, Windows 10/11 x64 |

> **Lưu ý tương thích máy cũ:** Ứng dụng được biên dịch bằng **C++ Win32 API thuần** kèm thư viện tĩnh (`/MT`, subsystem `6.00`), chạy mượt ngay cả trên **Windows Server 2008** hoặc **Windows 7** sạch chưa cài `.NET Framework`.

---

## Tính năng nổi bật

| Nhóm tính năng | Chi tiết hoạt động |
| :--- | :--- |
| **Bỏ dấu tiếng Việt chuẩn xác** | Chuyển đổi trọn vẹn mọi nguyên âm có dấu và chữ `đ`/`Đ`, hỗ trợ cả bảng mã dựng sẵn (**NFC**) lẫn tổ hợp (**NFD** thường gặp khi tải tệp từ macOS / Google Drive). |
| **Xóa kí tự đặc biệt** | Loại bỏ dấu câu, kí tự lạ, khoảng trắng thừa; tùy chọn thay thế bằng gạch dưới (`_`), gạch ngang (`-`), khoảng trắng (` `) hoặc nối liền. Tự động tránh các tên cấm của Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1–9`, `LPT1–9`). |
| **Chuyển chữ hoa / thường** | Hỗ trợ 5 chế độ: *Giữ nguyên*, `chữ thường`, `CHỮ IN HOA`, `Viết Hoa Từng Từ`, `Viết hoa đầu câu`, kèm tùy chọn giữ đuôi tệp chữ thường (không tách nhầm tên thư mục có dấu chấm như `v1.2.3`). |
| **Rút gọn tên thông minh** | Giới hạn độ dài phần tên gốc (**luôn giữ nguyên phần mở rộng `.ext`**) với 3 kiểu: *Cắt cuối ưu tiên nguyên từ*, *Cắt đúng số kí tự*, và *Giữ phần đầu & cuối* (tiện giữ ngày tháng, mã số). |
| **Xem trước & An toàn dữ liệu** | Bảng xem trước trực tiếp theo thời gian thực với màu sắc phân loại, bộ lọc *Chỉ hiện mục có thay đổi*, chọn/bỏ chọn từng dòng, kéo thả tệp/thư mục trực tiếp vào cửa sổ. |
| **Xử lý trùng tên & Đệ quy** | Tự động thêm hậu tố `_1`, `_2`, ... khi trùng tên ngay từ màn hình xem trước; hỗ trợ đổi tên đệ quy thư mục con từ cấp sâu trở ra; đổi tên chỉ khác hoa/thường an toàn qua 2 bước trên NTFS/SMB; hỗ trợ đường dẫn dài `\\?\`. |
| **Hoàn tác (Undo) 1 chạm** | Lưu lịch sử đợt đổi tên gần nhất và cho phép khôi phục nguyên trạng tên cũ chỉ với một lần bấm nút **Hoàn tác (Undo)**. |
| **Tự động cập nhật từ GitHub** | Tự động kiểm tra ngầm phiên bản mới trên GitHub khi khởi động (hoặc bấm **Kiểm tra cập nhật**), tải trực tiếp qua `WinHTTP` (TLS 1.2+), xác thực chữ ký tệp `.exe` (`MZ`/`PE`), tự thay thế tệp đang chạy và khởi động lại mà không cần bộ cài đặt rời. |

---

## Hướng dẫn sử dụng nhanh

1. Mở `RenameFile.exe`, bấm **Chọn thư mục...** hoặc **kéo thả trực tiếp** thư mục / các tệp vào cửa sổ ứng dụng.
2. Tích chọn các tùy chỉnh mong muốn (*Bỏ dấu tiếng Việt*, *Bỏ kí tự đặc biệt*, *Chữ hoa/thường*, *Rút gọn tên*, *Bao gồm thư mục con*...).
3. Kiểm tra cột **Tên mới (Xem trước)** và **Trạng thái** — có thể bỏ tick các mục không muốn đổi tên.
4. Bấm **Thực hiện đổi tên** và xác nhận. Nếu muốn quay lại tên ban đầu, bấm **Hoàn tác (Undo)**.

---

## Cấu trúc mã nguồn & Tự biên dịch

```text
vn-file-renamer/
├── assets/
│   ├── logo.png              # Logo nền trong suốt (512×512)
│   └── screenshot.png        # Ảnh giới thiệu giao diện ứng dụng
├── bin/
│   ├── RenameFile.exe        # Tệp chạy bản 32-bit phổ thông
│   └── RenameFile_x64.exe    # Tệp chạy bản 64-bit
├── src/
│   ├── version.h             # Định nghĩa phiên bản & cấu hình kho GitHub
│   ├── renamer.h / .cpp      # Lõi xử lý đổi tên, quét thư mục, chống trùng tên & hoàn tác
│   ├── updater.h / .cpp      # Lõi tự động kiểm tra, tải và tự cập nhật bản mới từ GitHub (WinHTTP)
│   ├── main.cpp              # Giao diện Win32 thuần (DPI-aware, Common Controls v6, Drag & Drop)
│   ├── app.ico               # Biểu tượng ứng dụng đa độ phân giải (16×16 đến 256×256)
│   ├── app.manifest          # Khai báo giao diện hiện đại & tương thích Windows
│   └── app.rc                # Tài nguyên biểu tượng & thông tin phiên bản
├── tests/
│   └── test_renamer.cpp      # Bộ kiểm thử tự động (47 kịch bản đơn vị, ổ đĩa & GitHub API)
└── build.bat                 # Script tự động biên dịch cả 2 bản x86 và x64 bằng MSVC
```

Để tự biên dịch lại từ mã nguồn (yêu cầu Visual Studio hoặc Build Tools for Visual Studio):

```bat
build.bat
```

---

## Tác giả & Liên hệ

- **Tác giả:** `lamhp`
- **Email:** [hophuonglam@outlook.com](mailto:hophuonglam@outlook.com)
- **Trang GitHub:** [github.com/phuonglam505](https://github.com/phuonglam505)
