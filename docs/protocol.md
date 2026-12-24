# TÀI LIỆU ĐẶC TẢ GIAO THỨC TẦNG ỨNG DỤNG
**Đề tài:** Quiz Castle - Học phần Thực hành Lập trình mạng

## 1. Tổng quan mô hình giao tiếp

Hệ thống sử dụng giao thức TCP cho kết nối lõi giữa Client và Server viết bằng C. Để phục vụ giao diện Web (React), hệ thống bố trí thêm một tầng Gateway trung gian chuyển tiếp giữa WebSocket và TCP:

- **Server C:** Lắng nghe kết nối TCP mặc định tại cổng `9000`.
- **Client Core C:** Kết nối trực tiếp tới Server C qua TCP socket cổng `9000`.
- **Gateway (Node.js):** Lắng nghe WebSocket tại cổng `8080`. Mỗi kết nối WebSocket từ trình duyệt sẽ tương ứng với một kết nối TCP riêng tới Server C, thực hiện chuyển đổi hai chiều giữa chuỗi JSON (phía trình duyệt) và dòng lệnh văn bản (phía Server C).

## 2. Quy tắc truyền nhận trên TCP và xử lý ranh giới thông điệp

Do TCP hoạt động theo cơ chế dòng byte (byte-stream) và không tự bảo toàn ranh giới giữa các lần gọi `send()` / `recv()`, hiện tượng dính gói hoặc vỡ gói có thể xảy ra khi truyền trên mạng. Hệ thống quy định cách đóng khung thông điệp như sau:

1. **Định dạng bản tin:** Văn bản mã hóa UTF-8, mỗi thông điệp nằm trên một dòng và kết thúc bằng ký tự xuống dòng `\n` (nếu có `\r\n` thì loại bỏ `\r` trước khi phân tích).
2. **Ký tự phân tách:**
   - Dấu gạch đứng `|` dùng để ngăn cách các trường chính trong một dòng lệnh.
   - Dấu hai chấm `:` dùng để ngăn cách các thuộc tính con bên trong một phần tử khi trả về danh sách.
   - Dữ liệu đầu vào của người dùng không được chứa các ký tự `\r`, `\n`, `|`.
3. **Kích thước tối đa:** Một dòng thông điệp có độ dài không vượt quá `4096` byte (kể cả ký tự `\n`).
4. **Cơ chế gửi và nhận:**
   - Phía gửi sử dụng hàm `send_all()` lặp lời gọi `send()` cho tới khi gửi đủ số byte của thông điệp.
   - Phía nhận duy trì bộ đệm riêng cho từng socket, đọc dữ liệu từ `recv()` vào bộ đệm và tách từng dòng theo ký tự `\n` thông qua hàm `recv_line()`. Phần byte chưa có `\n` được giữ lại chờ lần đọc tiếp theo.

## 3. Khuôn dạng thông điệp

### 3.1. Trên đường truyền TCP (Client C / Gateway <-> Server C)

- **Bản tin yêu cầu (Request):**
  ```text
  <TEN_LENH>|<req_id>|<tham_so_1>|<tham_so_2>|...\n
  ```
  Trong đó `req_id` là mã định danh yêu cầu do phía gửi tự sinh (ví dụ: `r1`, `r2`) nhằm đối chiếu kết quả trả về.

- **Bản tin phản hồi thành công (Response OK):**
  ```text
  OK|<req_id>|<du_lieu_1>|<du_lieu_2>|...\n
  ```

- **Bản tin phản hồi lỗi (Response Error):**
  ```text
  ERR|<req_id>|<ma_loi>|<mo_ta_loi>\n
  ```

- **Bản tin thông báo chủ động từ Server (Server Push):**
  ```text
  PUSH_<SU_KIEN>|0|<du_lieu_1>|<du_lieu_2>|...\n
  ```
  Trường `req_id` của bản tin Push luôn đặt bằng `0`.

### 3.2. Trên đường truyền WebSocket (React UI <-> Gateway)

Gateway ánh xạ trực tiếp dòng văn bản TCP sang đối tượng JSON theo quy ước:

- Client gửi yêu cầu:
  ```json
  { "reqId": "r1", "cmd": "AUTH_LOGIN", "args": ["hiepsi_01", "123"] }
  ```
- Phản hồi thành công:
  ```json
  { "type": "response", "ok": true, "reqId": "r1", "data": ["1", "hiepsi_01", "creature_knight"] }
  ```
- Phản hồi lỗi:
  ```json
  { "type": "response", "ok": false, "reqId": "r1", "code": "ERR_AUTH", "message": "Sai tai khoan hoac mat khau" }
  ```
- Bản tin Push:
  ```json
  { "type": "push", "cmd": "PUSH_JOIN_REQ", "data": ["1", "1", "3", "slime_03", "creature_slime"] }
  ```

## 4. Quản lý phiên và kiểm soát quyền truy cập

Server duy trì bảng phiên làm việc ánh xạ giữa `socket_fd` và `user_id` của người chơi:

- Khi socket mới kết nối (`accept()`), phiên ở trạng thái chưa xác thực (`user_id = 0`).
- Ở trạng thái chưa xác thực, Server chỉ chấp nhận các lệnh `PING`, `AUTH_REGISTER` và `AUTH_LOGIN`. Nếu Client gửi bất kỳ lệnh nghiệp vụ nào khác, bộ điều phối lệnh sẽ chặn lại và phản hồi:
  ```text
  ERR|<req_id>|ERR_UNAUTHORIZED|Chua dang nhap\n
  ```
- Mỗi tài khoản chỉ được phép đăng nhập trên một kết nối tại một thời điểm. Nếu tài khoản đang trực tuyến ở kết nối khác, yêu cầu đăng nhập mới bị từ chối với mã `ERR_ALREADY_ONLINE`.
- Khi người chơi gửi `AUTH_LOGOUT` hoặc khi kết nối TCP bị ngắt (`recv()` trả về `<= 0`), Server xóa thông tin phiên tương ứng và ghi nhận vào nhật ký hệ thống.

## 5. Tập lệnh giao thức chi tiết

### 5.1. Nhóm lệnh xác thực và quản lý phiên

| Tên lệnh | Tham số gửi | Dữ liệu trả về khi `OK` | Mô tả |
| :--- | :--- | :--- | :--- |
| `PING` | *(không có)* | `PONG` | Kiểm tra trạng thái kết nối tới Server |
| `AUTH_REGISTER` | `username\|password\|[avatar_id]` | `user_id\|username\|avatar_id` | Đăng ký tài khoản mới (mật khẩu được băm trước khi lưu DB) |
| `AUTH_LOGIN` | `username\|password` | `user_id\|username\|avatar_id` | Đăng nhập và gắn `user_id` vào phiên của socket hiện tại |
| `AUTH_LOGOUT` | *(không có)* | `user_id` | Đăng xuất khỏi phiên hiện tại |

Ví dụ trao đổi bản tin:
```text
Client -> Server: AUTH_REGISTER|r1|hiepsi_01|123456|creature_knight\n
Server -> Client: OK|r1|1|hiepsi_01|creature_knight\n

Client -> Server: AUTH_LOGIN|r2|hiepsi_01|123456\n
Server -> Client: OK|r2|1|hiepsi_01|creature_knight\n
```

### 5.2. Nhóm lệnh quản lý đội chơi (yêu cầu đã đăng nhập)

| Tên lệnh | Tham số gửi | Dữ liệu trả về khi `OK` | Mô tả |
| :--- | :--- | :--- | :--- |
| `TEAM_LIST` | *(không có)* | `so_luong\|id:ten:leaderId:avatar:soThanhVien\|...` | Lấy danh sách các đội đang có trên hệ thống |
| `TEAM_CREATE` | `ten_doi\|[avatar_id]` | `team_id\|ten_doi\|avatar_id` | Tạo đội mới, người tạo giữ vai trò đội trưởng |
| `TEAM_DELETE` | `team_id` | `team_id` | Giải tán đội (chỉ đội trưởng được thực hiện) |
| `TEAM_MEMBERS` | `team_id` | `so_luong\|userId:username:avatar:isLeader\|...` | Lấy danh sách thành viên trong đội (`isLeader` nhận `1` hoặc `0`) |
| `TEAM_JOIN_REQ` | `team_id` | `join_req_id` | Gửi yêu cầu xin gia nhập đội |
| `TEAM_REQUESTS` | `team_id` | `so_luong\|reqId:userId:username:avatar\|...` | Xem danh sách yêu cầu chờ duyệt (chỉ dành cho đội trưởng) |
| `TEAM_JOIN_APPROVE` | `join_req_id` | `team_id` | Đội trưởng đồng ý cho thành viên vào đội |
| `TEAM_JOIN_REJECT` | `join_req_id` | `join_req_id` | Đội trưởng từ chối yêu cầu xin vào đội |
| `TEAM_LEAVE` | `team_id` | `team_id` | Thành viên rời khỏi đội hiện tại |
| `TEAM_KICK` | `team_id\|target_user_id` | `target_user_id` | Đội trưởng mời thành viên ra khỏi đội |

Các bản tin Push phát sinh trong nhóm lệnh đội chơi:
- `PUSH_JOIN_REQ|0|<join_req_id>|<team_id>|<user_id>|<username>|<avatar_id>\n` (gửi tới đội trưởng khi có người xin vào đội).
- `PUSH_TEAM_UPDATE|0|<team_id>|<deleted|approved|rejected|member_left>\n` (cập nhật trạng thái đội cho các thành viên liên quan).
- `PUSH_KICKED|0|<team_id>\n` (thông báo cho thành viên bị mời khỏi đội).

### 5.3. Nhóm lệnh trong trận đấu (yêu cầu đã đăng nhập)

Các module Bản đồ, Khai thác tài nguyên và Chế tạo / Công thành sử dụng chung khuôn dạng thông điệp ở Mục 3.1 và đi qua cùng tầng kiểm tra phiên ở Mục 4:
- **Bản đồ và tài nguyên:** Sử dụng tiền tố lệnh `MAP_*`, `RES_*` và các bản tin thông báo `PUSH_MAP_UPDATE`, `PUSH_RESOURCE_UPDATE`.
- **Vũ khí và công thành:** Sử dụng tiền tố lệnh `CRAFT_*`, `CASTLE_*` và các bản tin thông báo `PUSH_CASTLE_UPDATE`, `PUSH_MATCH_END`.

## 6. Danh mục mã lỗi chuẩn

| Mã lỗi | Giải thích nguyên nhân |
| :--- | :--- |
| `ERR_BAD_ARGS` | Thiếu tham số bắt buộc hoặc định dạng dữ liệu gửi lên không hợp lệ |
| `ERR_UNAUTHORIZED` | Gửi lệnh yêu cầu xác thực khi phiên kết nối chưa đăng nhập |
| `ERR_AUTH` | Tên đăng nhập không tồn tại hoặc mật khẩu không chính xác |
| `ERR_EXISTS` | Tên tài khoản đăng ký đã tồn tại trong cơ sở dữ liệu |
| `ERR_ALREADY_ONLINE` | Tài khoản đang được đăng nhập trên một kết nối khác |
| `ERR_FORBIDDEN` | Người dùng không có quyền thực hiện thao tác này |
| `ERR_TEAM_NOT_FOUND` | Không tìm thấy đội chơi hoặc yêu cầu gia nhập tương ứng |
| `ERR_TEAM_EXISTS` | Tên đội bị trùng hoặc người chơi đã ở trong một đội khác |
| `ERR_TEAM_FULL` | Đội chơi đã đủ số lượng thành viên tối đa (3 người) |
| `ERR_UNKNOWN_CMD` | Tên lệnh không nằm trong tập lệnh hỗ trợ của Server |
| `ERR_INTERNAL` | Lỗi xử lý nội bộ tại Server hoặc lỗi truy vấn SQLite |
