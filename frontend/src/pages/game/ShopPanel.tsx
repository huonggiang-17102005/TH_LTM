import { useState } from "react"
import { Button } from "@/components/ui/8bit/button"
import { RetroCard } from "@/components/ui/RetroCard"
import { ask, errorText, type Request } from "./gameApi"

// Giá ở đây CHỈ ĐỂ HIỆN cho người chơi xem. Server mới là nơi tính tiền thật.
const ITEMS = [
  { id: 1, name: "Fence", price: "200 gỗ, 50 đá" },
  { id: 2, name: "Wood wall", price: "1000 gỗ, 100 đá, 100 sắt" },
  { id: 3, name: "Stone wall", price: "200 gỗ, 1000 đá, 200 sắt" },
  { id: 4, name: "Legend wall", price: "1000 gỗ, 2000 đá, 1000 sắt" },
  { id: 5, name: "Ballista", price: "1500 gỗ, 200 sắt" },
  { id: 6, name: "Catapult", price: "400 gỗ, 1500 đá, 300 sắt" },
  { id: 7, name: "Cannon", price: "500 gỗ, 2500 đá, 1800 sắt" },
]

type ShopPanelProps = {
  bag: number[]                            // bag[0] = số Fence đang có
  request: Request
  onBought: () => void
}

export function ShopPanel({ bag, request, onBought }: ShopPanelProps) {
  const [message, setMessage] = useState("")

  async function buy(item: number) {
    try {
      await ask(request, `SHOP_BUY|${item}|1`)
      setMessage("Mua thành công!")
      onBought()
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  return (
    <RetroCard>
      <h2 className="text-xl">Cửa hàng</h2>
      {ITEMS.map((item) => (
        <div key={item.id} className="flex items-center justify-between gap-4 py-3">
          <span>{item.name} ({item.price}) · đang có {bag[item.id - 1] ?? 0}</span>
          <Button onClick={() => buy(item.id)}>Mua</Button>
        </div>
      ))}
      {message && <p role="status">{message}</p>}
    </RetroCard>
  )
}