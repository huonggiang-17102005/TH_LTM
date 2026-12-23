// Bảng tài nguyên các đội. Dùng cho cả lúc đang chơi và trang kết quả.
// parts = phần sau chữ OK của RES_LIST: đội|vàng|sắt|đá|gỗ|đội|vàng|...

export function ResourceTable({ parts }: { parts: string[] }) {
  const rows = []
  for (let i = 0; i + 4 < parts.length; i += 5) rows.push(parts.slice(i, i + 5))

  return (
    <table className="w-full text-left">
      <thead>
        <tr><th>Hạng</th><th>Đội</th><th>Vàng</th><th>Sắt</th><th>Đá</th><th>Gỗ</th></tr>
      </thead>
      <tbody>
        {rows.map(([team, gold, iron, stone, wood], index) => (
          <tr key={team}>
            <td>{index + 1}</td><td>Đội #{team}</td>
            <td>{gold}</td><td>{iron}</td><td>{stone}</td><td>{wood}</td>
          </tr>
        ))}
      </tbody>
    </table>
  )
}