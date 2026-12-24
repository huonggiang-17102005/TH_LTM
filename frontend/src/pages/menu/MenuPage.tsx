import { useState } from "react"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { Button } from "@/components/ui/button"
import { Badge } from "@/components/ui/8bit/badge"
import {
  Dialog,
  DialogContent,
  DialogDescription,
  DialogFooter,
  DialogHeader,
  DialogTitle,
} from "@/components/ui/8bit/dialog"
import { CREATURE_AVATARS, type SpriteId } from "@/sprites"
import type { UserSession } from "@/pages/lobby/LobbyPage"

interface MenuPageProps {
  user: UserSession
  onGoToLobby: () => void
  onLogout: () => void
  onChangeAvatar?: (avatarId: SpriteId) => void
}

const AVATAR_NAMES: Record<SpriteId, string> = {
  castle: "Lâu Đài",
  creature_knight: "Hiệp Sĩ",
  creature_slime: "Slime",
  creature_mage: "Pháp Sư",
  creature_dragon: "Rồng Lửa",
  creature_orc: "Chiến Binh Orc",
  creature_cat: "Mèo Tinh Linh",
}

export default function MenuPage({
  user,
  onGoToLobby,
  onLogout,
  onChangeAvatar,
}: MenuPageProps) {
  const [openGuide, setOpenGuide] = useState(false)
  const [openProfile, setOpenProfile] = useState(false)

  return (
    <RetroBackground>
      {/* 1. Header: Logo Lâu đài + QUIZ CASTLE */}
      <div className="flex items-center justify-center gap-4 mb-6">
        <Sprite id="castle" scale={5} />
        <div className="flex flex-col text-left leading-[0.85] font-black tracking-widest text-primary retro">
          <span className="text-6xl md:text-7xl drop-shadow-[3px_3px_0_#ffffff]">
            QUIZ
          </span>
          <span className="text-6xl md:text-7xl drop-shadow-[3px_3px_0_#ffffff]">
            CASTLE
          </span>
        </div>
      </div>

      {/* 2. Khung Menu Chính */}
      <RetroCard className="w-full max-w-[400px] p-6 flex flex-col gap-5">
        {/* Thông tin người chơi đang đăng nhập */}
        <div className="flex items-center justify-between gap-3 border-[2.5px] border-foreground bg-white p-3">
          <div className="flex items-center gap-3">
            <div className="border-[2px] border-foreground bg-[#fff0f6] p-1.5">
              <Sprite id={user.avatarId} scale={3} />
            </div>
            <div className="flex flex-col">
              <span className="text-sm text-muted-foreground retro leading-none">
                Xin chào hiệp sĩ,
              </span>
              <span className="text-2xl font-bold text-foreground retro leading-tight">
                {user.username}
              </span>
              <span className="text-sm text-primary font-bold retro leading-none">
                {AVATAR_NAMES[user.avatarId] || "Tân Binh"} · ID #{user.id}
              </span>
            </div>
          </div>
          <Badge font="retro" className="text-xs px-2 py-0.5">
            ONLINE
          </Badge>
        </div>

        {/* Danh sách nút điều hướng chính */}
        <div className="flex flex-col gap-3">
          <Button
            type="button"
            onClick={onGoToLobby}
            className="w-full h-auto bg-primary hover:bg-primary/90 active:translate-y-0.5 rounded-none border-[3px] border-foreground shadow-[3px_3px_0px_#3b1d37] active:shadow-none py-3 text-2xl font-bold tracking-wider text-primary-foreground retro cursor-pointer transition-all"
          >
            ⚔️ PHÒNG CHỜ &amp; ĐỘI CHƠI
          </Button>

          <Button
            type="button"
            variant="secondary"
            onClick={() => setOpenProfile(true)}
            className="w-full h-auto bg-[#ffc9de] hover:bg-[#ffaecb] active:translate-y-0.5 rounded-none border-[2.5px] border-foreground shadow-[3px_3px_0px_#3b1d37] active:shadow-none py-2.5 text-xl font-bold tracking-wide text-foreground retro cursor-pointer transition-all"
          >
            🛡️ HỒ SƠ &amp; NHÂN VẬT
          </Button>

          <Button
            type="button"
            variant="secondary"
            onClick={() => setOpenGuide(true)}
            className="w-full h-auto bg-[#fff0f6] hover:bg-[#ffe4ef] active:translate-y-0.5 rounded-none border-[2.5px] border-foreground shadow-[3px_3px_0px_#3b1d37] active:shadow-none py-2.5 text-xl font-bold tracking-wide text-foreground retro cursor-pointer transition-all"
          >
            📜 LUẬT CHƠI QUIZ CASTLE
          </Button>

          <Button
            type="button"
            variant="outline"
            onClick={onLogout}
            className="w-full h-auto mt-1 bg-white hover:bg-[#fce8eb] active:translate-y-0.5 rounded-none border-[2.5px] border-[#8c2f23] py-2 text-lg font-bold tracking-wide text-[#8c2f23] retro cursor-pointer transition-all"
          >
            ĐĂNG XUẤT
          </Button>
        </div>
      </RetroCard>

      {/* Dialog 8-bit: Hồ sơ & đổi linh vật đại diện */}
      <Dialog open={openProfile} onOpenChange={setOpenProfile}>
        <DialogContent font="retro" className="max-w-sm p-6">
          <DialogHeader>
            <DialogTitle className="text-2xl font-bold text-primary text-center">
              HỒ SƠ HIỆP SĨ
            </DialogTitle>
            <DialogDescription className="text-base text-muted-foreground text-center retro">
              Thông tin tài khoản &amp; chọn linh vật hiển thị
            </DialogDescription>
          </DialogHeader>

          <div className="flex flex-col items-center gap-3 py-2">
            <div className="border-[2.5px] border-foreground bg-white p-3">
              <Sprite id={user.avatarId} scale={4} />
            </div>
            <div className="text-center retro">
              <p className="text-2xl font-bold text-foreground">
                {user.username}
              </p>
              <p className="text-base text-muted-foreground">
                Mã người chơi: #{user.id} · {AVATAR_NAMES[user.avatarId]}
              </p>
            </div>

            {onChangeAvatar && (
              <div className="w-full mt-2">
                <p className="text-base font-bold text-foreground retro mb-2 text-center">
                  Chọn linh vật đại diện:
                </p>
                <div className="grid grid-cols-3 gap-2">
                  {CREATURE_AVATARS.map((av) => {
                    const active = av === user.avatarId
                    return (
                      <button
                        key={av}
                        type="button"
                        onClick={() => onChangeAvatar(av)}
                        className={`flex flex-col items-center gap-1 p-2 border-[2px] cursor-pointer transition-colors ${
                          active
                            ? "border-primary bg-[#ffc9de]"
                            : "border-foreground bg-white hover:bg-[#fff0f6]"
                        }`}
                      >
                        <Sprite id={av} scale={2} />
                        <span className="text-xs font-bold text-foreground retro">
                          {AVATAR_NAMES[av]}
                        </span>
                      </button>
                    )
                  })}
                </div>
              </div>
            )}
          </div>

          <DialogFooter>
            <Button
              type="button"
              onClick={() => setOpenProfile(false)}
              className="w-full h-auto bg-primary hover:bg-primary/90 rounded-none border-[2.5px] border-foreground py-2 text-lg font-bold text-primary-foreground retro cursor-pointer"
            >
              ĐÓNG
            </Button>
          </DialogFooter>
        </DialogContent>
      </Dialog>

      {/* Dialog 8-bit: Luật chơi */}
      <Dialog open={openGuide} onOpenChange={setOpenGuide}>
        <DialogContent font="retro" className="max-w-md p-6">
          <DialogHeader>
            <DialogTitle className="text-2xl font-bold text-primary text-center">
              LUẬT CHƠI QUIZ CASTLE
            </DialogTitle>
            <DialogDescription className="text-base text-muted-foreground text-center retro">
              Chiến thuật đồng đội &amp; giải đố thời gian thực
            </DialogDescription>
          </DialogHeader>

          <div className="flex flex-col gap-2.5 text-base text-foreground retro py-2">
            <div className="border-[2px] border-foreground bg-white p-2.5">
              <strong>1. Lập đội (Tối đa 3 người):</strong> Tạo đội mới hoặc xin
              gia nhập các đội đang chờ tại Phòng Chờ.
            </div>
            <div className="border-[2px] border-foreground bg-white p-2.5">
              <strong>2. Khai thác tài nguyên:</strong> Trả lời đúng câu hỏi
              trắc nghiệm tại các mỏ để thu thập Gỗ, Đá, Sắt và Vàng.
            </div>
            <div className="border-[2px] border-foreground bg-white p-2.5">
              <strong>3. Chế tạo &amp; Phòng thủ:</strong> Dùng tài nguyên rèn vũ
              khí công thành và xây tường bảo vệ lâu đài của đội.
            </div>
            <div className="border-[2px] border-foreground bg-white p-2.5">
              <strong>4. Chiếm lĩnh Lâu Đài:</strong> Tấn công và giải đố hạ gục
              phòng tuyến đối phương. Đội giữ nhiều lâu đài nhất khi hết giờ sẽ
              chiến thắng!
            </div>
          </div>

          <DialogFooter>
            <Button
              type="button"
              onClick={() => setOpenGuide(false)}
              className="w-full h-auto bg-primary hover:bg-primary/90 rounded-none border-[2.5px] border-foreground py-2 text-lg font-bold text-primary-foreground retro cursor-pointer"
            >
              ĐÃ HIỂU!
            </Button>
          </DialogFooter>
        </DialogContent>
      </Dialog>
    </RetroBackground>
  )
}
