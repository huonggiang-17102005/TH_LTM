import { useState } from "react"
import { Timer, Users } from "lucide-react"
import { ResAmount, Tabs } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { Sprite } from "@/components/ui/Sprite"
import { Dialog, DialogContent, DialogFooter, DialogHeader, DialogTitle } from "@/components/ui/8bit/dialog"
import { CASTLE_GOLD, MINE_TYPES, RANK_ORDER, TICK_SECONDS, WALLS, WEAPONS } from "@/lib/gameData"

type Tab = "team" | "mine" | "castle" | "win"

/** Mỗi dòng luật: icon + số, gần như không có câu */
function Row({ children }: { children: React.ReactNode }) {
  return <li className="flex flex-wrap items-center gap-2 border-[2px] border-foreground bg-white px-2.5 py-1.5">{children}</li>
}

export function RulesDialog({ open, onClose }: { open: boolean; onClose: () => void }) {
  const [tab, setTab] = useState<Tab>("castle")

  return (
    <Dialog open={open} onOpenChange={(o) => !o && onClose()}>
      <DialogContent font="retro" className="p-6 sm:max-w-lg">
        <DialogHeader>
          <DialogTitle className="text-center text-2xl font-bold text-primary">LUẬT CHƠI</DialogTitle>
        </DialogHeader>

        <Tabs
          value={tab}
          onChange={setTab}
          items={[
            { value: "team", label: <Users className="size-5" />, title: "Đội" },
            { value: "mine", label: <Sprite id="ic_mine" scale={2} />, title: "Bãi" },
            { value: "castle", label: <Sprite id="castle" scale={2} />, title: "Lâu đài" },
            { value: "win", label: <Sprite id="ic_trophy" scale={2} />, title: "Thắng thua" },
          ]}
        />

        <ul className="flex flex-col gap-2 text-lg text-foreground retro">
          {tab === "team" && <>
            <Row><Users className="size-5" /> Tối đa 3 người / đội</Row>
            <Row>Vào đội: xin vào (đội trưởng duyệt) hoặc nhận lời mời</Row>
            <Row><Sprite id="ic_crown" scale={2} /> Đội trưởng: duyệt, mời, xóa, bắt đầu trận</Row>
            <Row>Cần ≥ 2 đội. Bắt đầu là <b>mọi đội</b> cùng vào trận</Row>
            <Row><Timer className="size-5" /> Trận dài 4 giờ</Row>
          </>}

          {tab === "mine" && <>
            <Row><Sprite id="ic_mine" scale={2} /> 6 bãi × 3 câu hỏi</Row>
            {MINE_TYPES.map((t) => (
              <Row key={t.id}>Đúng 1 câu → <ResAmount res={t.key} value={t.income} sign /> mỗi {TICK_SECONDS}s, tới hết trận</Row>
            ))}
            <Row>Trả lời sai: đợi 1 phút mới được trả lời câu hỏi khác</Row>
          </>}

          {tab === "castle" && <>
            <Row>Trả lời đúng → chiếm <Sprite id="castle" scale={2} /> → <ResAmount res="gold" value={CASTLE_GOLD} sign /> mỗi {TICK_SECONDS}s</Row>
            <Row>Trả lời sai: đợi 1 phút mới được trả lời câu hỏi khác</Row>
            <Row>
              Giữ:
              {WALLS.map((w) => (
                <span key={w.id} className="inline-flex items-center gap-1"><Sprite id={w.sprite} scale={2} />{w.power}</span>
              ))}
              <Sprite id="ic_def" scale={2} />
            </Row>
            <Row>
              Phá:
              {WEAPONS.map((w) => (
                <span key={w.id} className="inline-flex items-center gap-1"><Sprite id={w.sprite} scale={2} />{w.power}</span>
              ))}
              <Sprite id="ic_atk" scale={2} /> (dùng 1 lần)
            </Row>
            <Row><Sprite id="ic_atk" scale={2} /> ≥ <Sprite id="ic_def" scale={2} /> → phá 1 tường</Row>
            <Row>Phá <b>hết</b> tường mới được trả lời để chiếm</Row>
            <Row><span className="text-[#8c2f23]">⚠ Thua vẫn mất vũ khí</span></Row>
          </>}

          {tab === "win" && <>
            <Row><Timer className="size-5" /> Hết 4 giờ → xếp hạng</Row>
            <Row>
              {RANK_ORDER.map((k, i) => (
                <span key={k} className="inline-flex items-center gap-1">
                  {i > 0 && "→"} <ResAmount res={k} value="" />
                </span>
              ))}
            </Row>
            <Row>Chỉ tính tài nguyên đang có. Đồ đã mua không tính</Row>
            <Row>Bằng nhau hết → đồng hạng</Row>
          </>}
        </ul>

        <DialogFooter>
          <RetroButton variant="primary" className="w-full" onClick={onClose}>ĐÃ HIỂU</RetroButton>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
