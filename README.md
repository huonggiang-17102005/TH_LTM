# Quiz Castle

Ứng dụng game chiến thuật & trắc nghiệm nhiều người dùng, sử dụng **React + Vite + Tailwind** ở frontend và **Supabase** (PostgreSQL, Auth, Row Level Security, Realtime, Storage) ở backend.

## Cấu trúc thư mục

- `supabase/schema.sql`: Schema PostgreSQL, trigger tự tạo profile, giới hạn 3 thành viên/đội, RLS phân quyền theo user, Realtime và Storage bucket `avatars`.
- `frontend/`: Giao diện React (`src/pages/login/`, `src/pages/lobby/`), kết nối Supabase qua `src/lib/supabase.ts` và `src/lib/wsClient.ts`.
- `gateway/`: WebSocket Gateway tùy chọn (`--supabase` hoặc `--mock` hoặc nối TCP tới Server C).
- `server/`, `client_core/`, `common/`, `tests/`: Phần lõi TCP C và unit tests (`Makefile`).

## Hướng dẫn chạy nhanh (cho thành viên mới)

### 1. Nạp Database lên Supabase
1. Tạo project trên [Supabase](https://supabase.com).
2. Vào **SQL Editor**, copy toàn bộ nội dung file `supabase/schema.sql` và bấm **Run**.
3. (Tuỳ chọn) Vào **Authentication → Providers → Email** và tắt **Confirm email** nếu muốn đăng ký xong đăng nhập ngay.

### 2. Cấu hình biến môi trường
Copy `frontend/.env.example` thành `frontend/.env` và điền thông tin từ **Project Settings → API** trên Supabase:

```env
VITE_SUPABASE_URL=https://YOUR_PROJECT_ID.supabase.co
VITE_SUPABASE_ANON_KEY=YOUR_SUPABASE_ANON_KEY
```

### 3. Cài đặt & chạy Frontend
```bash
cd frontend
npm install
npm run dev
```

## Quy tắc bảo mật cho cả nhóm
- **Không bao giờ commit file `.env`** lên Git (đã được chặn sẵn trong `.gitignore`).
- Frontend chỉ dùng `VITE_SUPABASE_ANON_KEY` (mọi quyền truy cập đều bị kiểm soát bởi **RLS** trên Postgres).
- `SUPABASE_SERVICE_ROLE_KEY` chỉ dùng ở backend/gateway (`gateway/.env`), tuyệt đối không đưa lên frontend.
