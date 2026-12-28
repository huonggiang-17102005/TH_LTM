export interface PushEvent {
  type: "push"
  cmd: string
  data: string[]
}

interface ResponseEvent {
  type: "response"
  ok: boolean
  reqId: string
  data?: string[]
  code?: string
  message?: string
}

type PushListener = (event: PushEvent) => void

/** Lỗi server trả về: giữ cả mã lỗi (code) để giao diện dịch sang tiếng Việt */
export class ServerError extends Error {
  readonly code: string
  constructor(code: string, message: string) {
    super(message)
    this.code = code
  }
}

class WsClient {
  private ws: WebSocket | null = null
  private connectPromise: Promise<void> | null = null
  private pending = new Map<
    string,
    { resolve: (data: string[]) => void; reject: (err: Error) => void }
  >()
  private listeners = new Set<PushListener>()
  private seq = 1
  private url: string

  constructor() {
    // Mặc định nối tới gateway trên cùng máy đã mở trang (chơi qua LAN không cần .env)
    this.url =
      (import.meta as unknown as { env?: Record<string, string> }).env
        ?.VITE_WS_URL || `ws://${window.location.hostname || "localhost"}:8080`
  }

  connect(): Promise<void> {
    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      return Promise.resolve()
    }
    if (this.connectPromise) {
      return this.connectPromise
    }

    this.connectPromise = new Promise((resolve, reject) => {
      const socket = new WebSocket(this.url)
      this.ws = socket

      socket.onopen = () => {
        this.connectPromise = null
        resolve()
      }

      socket.onerror = () => {
        this.connectPromise = null
        reject(new Error("Không thể kết nối tới Gateway WebSocket"))
      }

      socket.onclose = () => {
        this.connectPromise = null
        for (const [, p] of this.pending) {
          p.reject(new Error("Mất kết nối tới Gateway"))
        }
        this.pending.clear()
        // Mất kết nối = mất phiên đăng nhập phía server: báo cho giao diện như một push
        for (const fn of this.listeners) {
          fn({ type: "push", cmd: "PUSH_DISCONNECTED", data: [] })
        }
      }

      socket.onmessage = (ev) => {
        try {
          const msg = JSON.parse(String(ev.data)) as ResponseEvent | PushEvent
          if (msg.type === "response") {
            const p = this.pending.get(msg.reqId)
            if (p) {
              this.pending.delete(msg.reqId)
              if (msg.ok) {
                p.resolve(msg.data || [])
              } else {
                p.reject(new ServerError(msg.code || "ERR_UNKNOWN", msg.message || msg.code || "Lỗi server"))
              }
            }
          } else if (msg.type === "push") {
            for (const fn of this.listeners) {
              fn(msg)
            }
          }
        } catch {
          // ignore malformed frames
        }
      }
    })

    return this.connectPromise
  }

  async sendCommand(cmd: string, args: (string | number)[] = []): Promise<string[]> {
    await this.connect()
    if (!this.ws || this.ws.readyState !== WebSocket.OPEN) {
      throw new Error("WebSocket chưa sẵn sàng")
    }
    const reqId = `r${this.seq++}`
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.pending.has(reqId)) {
          this.pending.delete(reqId)
          reject(new Error(`Hết thời gian chờ phản hồi (${cmd})`))
        }
      }, 8000)

      this.pending.set(reqId, {
        resolve: (data) => {
          clearTimeout(timer)
          resolve(data)
        },
        reject: (err) => {
          clearTimeout(timer)
          reject(err)
        },
      })

      this.ws!.send(
        JSON.stringify({
          reqId,
          cmd,
          args: args.map((a) => String(a)),
        })
      )
    })
  }

  onPush(listener: PushListener): () => void {
    this.listeners.add(listener)
    return () => {
      this.listeners.delete(listener)
    }
  }
}

export const wsClient = new WsClient()
