# Phần D — Lâu đài và chiến đấu

## Ghép vào dự án

- **A:** Dispatcher chuyển dòng lệnh đã tách tới `castle_handle`. Tạo `CastleActor` từ phiên đăng nhập và trận hiện tại của người chơi. Hàm trả về 0 nếu lệnh thuộc module khác. Gửi phản hồi qua hàm `send_all` dùng chung. Client Core truyền hàm gửi dòng vào `CastleClient` và gọi `client_castle_attack_event` khi nhận push.
- **B:** Cài adapter `CastleStore` trong lớp DB. `begin` kiểm tra đội còn tham gia trận đang chạy và giữ transaction/khóa xuyên suốt thao tác. `load/save` dùng khóa `(match_id, castle_id)`. `take_item` trừ đúng một vật phẩm trong kho đội của cùng trận. `end(0)` rollback cả kho lẫn lâu đài. `end(1)` phải rollback nếu commit lỗi và luôn nhả khóa. Dùng chung cơ chế đồng bộ với các thao tác kho và kết thúc trận. `push` gửi tới các phiên online của đội phòng thủ sau khi commit, dùng hàng đợi hoặc cơ chế gửi đồng bộ của server để tránh xen byte. Tích hợp log ở dispatcher hoặc lớp ghi log chung.
- **C:** Khi tạo bản đồ, tạo ba trạng thái lâu đài với `owner_team = 0`, bốn bộ đếm tường bằng 0, `revision = 0`. Có thể đặt `question` lần lượt là 0, 1 và 2 để ba lâu đài mở đầu bằng các câu khác nhau. Cửa hàng dùng mã vật phẩm bên dưới. Timer của C đọc chủ hiện tại trong cùng cơ chế đồng bộ và cộng 5 vàng mỗi chu kỳ 30 giây cho mỗi lâu đài đội nắm giữ.
- **React/Gateway:** Từ bản đồ, render `CastlePage` với `castleId`, `teamId`, `request` và `subscribe`. Truyền thêm `inventory`, `teamNames`, `onInventoryChanged` và `onBack` khi có dữ liệu tương ứng. `request` nhận chuỗi lệnh chưa có newline và trả Promise cho dòng phản hồi tương ứng. `subscribe` đăng ký nhận push và trả hàm hủy đăng ký. Adapter của B chuyển dữ liệu giữa contract này và JSON WebSocket của nhóm, giữ đúng thứ tự hoặc correlation ID của từng request.

## Lệnh đề xuất cho giao thức chung

TCP dùng UTF-8 và kết thúc từng dòng bằng LF. Dispatcher bỏ LF và CR nếu có trước khi gọi handler. Các tham số số dùng hệ thập phân. ID lâu đài, đội và trận nằm trong phạm vi số nguyên dương của C. `revision` là số nguyên không dấu 32 bit.

| Client → server | Phản hồi khi thành công |
| --- | --- |
| `CASTLE_INFO\|castle` | Snapshot `OK\|owner\|revision\|fence\|wood\|stone\|legend` |
| `CASTLE_EQUIP\|castle\|wall` | Snapshot sau khi trang bị |
| `CASTLE_ATTACK\|castle\|weapon\|wall\|revision` | `OK\|destroyed`, với 1 nếu phá được một lớp và 0 nếu ATK thấp hơn DEF |
| `CASTLE_QUESTION\|castle` | `OK\|revision\|prompt\|A\|B\|C\|D` |
| `CASTLE_CAPTURE\|castle\|revision\|option` | Snapshot sau khi chuyển chủ. `option` từ 1 đến 4 |

Snapshot có `owner = 0` khi lâu đài chưa có chủ. Bốn trường cuối là số lớp theo từng loại tường. Sức phòng thủ được tính cho từng lớp. Đội tấn công chọn loại tường để đánh và mỗi đòn đạt ngưỡng chỉ phá một lớp. Một đòn hợp lệ tiêu hao một vũ khí kể cả khi ATK thấp hơn DEF. Người chiếm phải phá hết tường và trả lời đúng. Thành công đổi chủ, tăng revision và chuyển sang câu kế tiếp. Lệnh tấn công hoặc chiếm dựa trên revision cũ trả `STALE_CASTLE` trước khi trừ kho hoặc đổi chủ.

Push tới đội đang phòng thủ lúc đòn đánh được xử lý: `CASTLE_ATTACKED|castle|attacker_team|weapon|wall|destroyed`. Mọi đòn hợp lệ phát push sau commit, kể cả đòn yếu.

Phản hồi lỗi có dạng `ERR|code`. Các mã gồm `BAD_ARGS`, `FORBIDDEN`, `CASTLE_NOT_FOUND`, `ITEM_UNAVAILABLE`, `STALE_CASTLE`, `NO_WALL`, `CASTLE_DEFENDED`, `WRONG_ANSWER` và `STORAGE`.

| Mã | Vật phẩm | Sức mạnh |
| --- | --- | --- |
| 1 | Fence | 200 DEF |
| 2 | Wood wall | 1000 DEF |
| 3 | Stone wall | 3000 DEF |
| 4 | Legend wall | 8000 DEF |
| 5 | Ballista | 1000 ATK |
| 6 | Catapult | 3000 ATK |
| 7 | Cannon | 8000 ATK |

## Kiểm thử riêng

Chạy tại thư mục gốc bằng GCC có pthread (Linux hoặc MinGW-w64 POSIX).

```sh
gcc -std=c11 -Wall -Wextra -Werror -pedantic -pthread server/castle.c client/client_castle.c tests/castle_test.c -o castle_test
./castle_test
```

Test dùng kho RAM có mutex và rollback. Các hàm Client Core đi qua cùng entry point của handler bằng transport giả. Test bao phủ phân quyền, bốn loại tường, ba loại vũ khí, trừ kho, rollback, push, đổi câu hỏi và hai đội đồng thời chiếm một lâu đài.
