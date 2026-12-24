# Phần D — Lâu đài và chiến đấu

## Chạy phần D trong trận

Chạy `quiz_server` hoặc `quiz_server_stub` ở thư mục gốc, gateway ở chế độ TCP và frontend ở chế độ dev. Tạo ít nhất hai đội, vào màn trận từ sảnh và dùng tài khoản đội trưởng để bắt đầu. Chọn một trong ba lâu đài trên bản đồ hoặc dùng nút bên dưới bản đồ.

- Đấu trường dùng chung kho và khóa của C. `SHOP_BUY` thêm vật phẩm vào kho này, còn `CASTLE_EQUIP` và `CASTLE_ATTACK` tiêu thụ trực tiếp từ cùng kho.
- Chủ lâu đài trên bản đồ, đội nhận vàng theo chu kỳ và chủ hiển thị trong màn chi tiết đều đọc cùng trạng thái. Bắt đầu trận mới xóa tường, chủ cũ và vô hiệu revision cũ.
- Tài khoản và đội vẫn dùng DB của server. Dữ liệu trận đang chạy theo mô hình trong bộ nhớ của phần C. Adapter SQLite phần D có bài test riêng dành cho lúc nhóm chuyển toàn bộ trận và kho sang SQLite.
- Chạy `make test_game` rồi `./test_game` để thử luồng mua, trang bị, tấn công và chiếm lại, sau đó xác nhận đội mới nhận vàng.

## Adapter lưu trận vào SQLite

- **Dispatcher:** Luồng đang chạy gọi `game_handle` sau khi xác thực. Nếu nhóm chuyển trận sang SQLite, đổi điểm gọi các lệnh lâu đài sang `castle_db_handle` trong cùng lần chuyển kho và trạng thái trận. Dùng bộ đệm trả lời ít nhất 576 byte. Client Core truyền hàm gửi dòng và mã request vào `CastleClient`, gọi `client_castle_attack_event` khi nhận push.
- **DB:** Nạp lại `server/db/schema.sql` bằng luồng nạp schema hiện có. Bảng `castle_combat` bổ sung bộ đếm bốn loại tường và revision. Lâu đài chưa có hàng trong bảng mới sẽ đọc tường cũ từ `castles.defense_item`. Phần D ghi cả hai bảng và trừ `inventory` trong cùng transaction. Hai trường `defense_item` và `def_value` của bảng cũ phản ánh lớp mạnh nhất còn lại. Phần D là nơi cập nhật phòng thủ sau khi trận bắt đầu.
- **C:** Bản đồ tạo lâu đài trong `castles`, gán đội vào trận qua `teams.match_id` và cập nhật trạng thái trận. Kho dùng `item_type = 'defense'` hoặc `'weapon'` cùng mã chữ bên dưới. Câu hỏi lấy từ `questions` với `category = 'castle'`, bốn lựa chọn trong `options_json`, `correct_index` từ 0 đến 3. Cần ít nhất hai câu để luân chuyển. Nội dung câu hỏi và lựa chọn cần vừa dòng phản hồi 512 byte trước khi gắn mã request và tránh các ký tự `|`, CR, LF. Nếu lâu đài có `current_question_id` rỗng thì lấy câu đầu. Timer của C đọc `castles.owner_team_id` để cộng vàng.
- **React/Gateway:** `CastlePage` mặc định dùng `wsClient` và nhận push qua gateway hiện có. Bản đồ truyền `castleId`, `teamId` và tùy chọn `inventory`, `teamNames`, `onInventoryChanged`, `onBack`. Gateway chạy chế độ TCP để gửi các lệnh D đến server C.

## Lệnh đề xuất cho giao thức chung

TCP dùng UTF-8 và kết thúc từng dòng bằng LF. Bảng dưới mô tả payload. Trên TCP thật, chèn mã request sau tên lệnh hoặc trạng thái, ví dụ `CASTLE_INFO|r1|1` và `OK|r1|0|0|0|0|0|0`. Các tham số số dùng hệ thập phân. ID lâu đài, đội và trận nằm trong phạm vi số nguyên dương của C. `revision` là số nguyên không dấu 32 bit.

| Client → server | Phản hồi khi thành công |
| --- | --- |
| `CASTLE_INFO\|castle` | Snapshot `OK\|owner\|revision\|fence\|wood\|stone\|legend` |
| `CASTLE_EQUIP\|castle\|wall` | Snapshot sau khi trang bị |
| `CASTLE_ATTACK\|castle\|weapon\|wall\|revision` | `OK\|destroyed`, với 1 nếu phá được một lớp và 0 nếu ATK thấp hơn DEF |
| `CASTLE_QUESTION\|castle` | `OK\|revision\|prompt\|A\|B\|C\|D` |
| `CASTLE_CAPTURE\|castle\|revision\|option` | Snapshot sau khi chuyển chủ. `option` từ 1 đến 4 |

Snapshot có `owner = 0` khi lâu đài chưa có chủ. Bốn trường cuối là số lớp theo từng loại tường. Sức phòng thủ được tính cho từng lớp. Đội tấn công chọn loại tường để đánh và mỗi đòn đạt ngưỡng chỉ phá một lớp. Một đòn hợp lệ tiêu hao một vũ khí kể cả khi ATK thấp hơn DEF. Người chiếm phải phá hết tường và trả lời đúng. Thành công đổi chủ, tăng revision và chuyển sang câu kế tiếp. Lệnh tấn công hoặc chiếm dựa trên revision cũ trả `STALE_CASTLE` trước khi trừ kho hoặc đổi chủ.

Push tới đội đang phòng thủ lúc đòn đánh được xử lý có dạng `PUSH_CASTLE_ATTACKED|0|castle|attacker_team|weapon|wall|destroyed`. Mọi đòn hợp lệ phát push sau commit, kể cả đòn yếu.

Phản hồi lỗi TCP có dạng `ERR|request_id|code|code`. Các mã gồm `BAD_ARGS`, `FORBIDDEN`, `CASTLE_NOT_FOUND`, `ITEM_UNAVAILABLE`, `STALE_CASTLE`, `NO_WALL`, `CASTLE_DEFENDED`, `WRONG_ANSWER`, `QUESTION_UNAVAILABLE` và `STORAGE`.

| Mã lệnh | `inventory.item_id` | Sức mạnh |
| --- | --- | --- |
| 1 | `fence` | 200 DEF |
| 2 | `wood_wall` | 1000 DEF |
| 3 | `stone_wall` | 3000 DEF |
| 4 | `legend_wall` | 8000 DEF |
| 5 | `ballista` | 1000 ATK |
| 6 | `catapult` | 3000 ATK |
| 7 | `cannon` | 8000 ATK |

## Kiểm thử riêng

Chạy tại thư mục gốc bằng GCC có pthread (Linux hoặc MinGW-w64 POSIX).

```sh
gcc -std=c11 -Wall -Wextra -Werror -pedantic -pthread server/castle.c client/client_castle.c tests/castle_test.c -o castle_test
./castle_test
```

Test dùng kho RAM có mutex và rollback. Các hàm Client Core đi qua cùng entry point của handler bằng transport giả. Test bao phủ phân quyền, bốn loại tường, ba loại vũ khí, trừ kho, rollback, push, đổi câu hỏi và hai đội đồng thời chiếm một lâu đài.

Chạy `make test_castle_sqlite` rồi `./test_castle_sqlite` với SQLite có hỗ trợ JSON để kiểm thử adapter trên DB SQLite thật. Test nạp schema vào bộ nhớ, tạo dữ liệu mẫu, ép lỗi ghi để kiểm tra rollback, rồi kiểm tra push và cập nhật chủ trong bảng `castles`.
