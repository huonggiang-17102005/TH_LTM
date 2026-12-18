import net from "node:net";
import { WebSocketServer } from "ws";
import {
  handleSupabaseGatewayCommand,
  isSupabaseGatewayEnabled,
} from "./supabaseAdapter.js";

const WS_PORT = Number(process.env.WS_PORT || 8080);
const TCP_HOST = process.env.TCP_HOST || "127.0.0.1";
const TCP_PORT = Number(process.env.TCP_PORT || 9000);
const IS_MOCK =
  process.argv.includes("--mock") || process.env.MOCK_SERVER === "1";
const IS_SUPABASE =
  process.argv.includes("--supabase") || isSupabaseGatewayEnabled;

/**
 * Chuyển đổi JSON từ React -> dòng lệnh text cho Server C:
 * { reqId: "r1", cmd: "TEAM_CREATE", args: ["RongLua", "creature_knight"] }
 * => "TEAM_CREATE|r1|RongLua|creature_knight\n"
 */
function encodeCommand(msg) {
  const cmd = String(msg.cmd || "").trim();
  const reqId = String(msg.reqId || "0").trim();
  const args = Array.isArray(msg.args)
    ? msg.args.map((a) => String(a).replace(/[\r\n|]/g, " "))
    : [];
  return [cmd, reqId, ...args].join("|") + "\n";
}

/**
 * Phân tích dòng text từ Server C -> JSON cho React:
 * - OK|<reqId>|<...payload>
 * - ERR|<reqId>|<errCode>|<message>
 * - PUSH_*|0|<...payload>
 */
function decodeServerLine(line) {
  const parts = line.split("|");
  const head = parts[0] || "";
  if (head === "OK") {
    return {
      type: "response",
      ok: true,
      reqId: parts[1] || "",
      data: parts.slice(2),
    };
  }
  if (head === "ERR") {
    return {
      type: "response",
      ok: false,
      reqId: parts[1] || "",
      code: parts[2] || "ERR_UNKNOWN",
      message: parts[3] || "Lỗi không xác định",
    };
  }
  if (head.startsWith("PUSH_")) {
    return {
      type: "push",
      cmd: head,
      data: parts.slice(2),
    };
  }
  return { type: "raw", line };
}

/* ======================== MOCK STATE (khi chưa chạy Server C) ======================== */
const mockState = {
  nextUserId: 4,
  nextTeamId: 3,
  nextReqId: 2,
  users: [
    { id: 1, username: "hiepsi_01", password: "123", avatarId: "creature_knight" },
    { id: 2, username: "phapsu_02", password: "123", avatarId: "creature_mage" },
    { id: 3, username: "slime_03", password: "123", avatarId: "creature_slime" },
  ],
  teams: [
    {
      id: 1,
      name: "Bạch Hổ",
      leaderId: 1,
      avatarId: "creature_knight",
      members: [1, 2],
    },
    {
      id: 2,
      name: "Hắc Long",
      leaderId: 3,
      avatarId: "creature_dragon",
      members: [3],
    },
  ],
  joinRequests: [
    // { id: 1, teamId: 1, userId: 3, status: "pending" }
  ],
  onlineSockets: new Map(), // userId -> Set<WebSocket>
};

function sendMockPush(userId, cmd, data) {
  const set = mockState.onlineSockets.get(userId);
  if (!set) return;
  const payload = JSON.stringify({ type: "push", cmd, data });
  for (const ws of set) {
    if (ws.readyState === ws.OPEN) ws.send(payload);
  }
}

function handleMockCommand(ws, session, msg) {
  const { reqId = "", cmd = "", args = [] } = msg;
  const ok = (data) =>
    ws.send(JSON.stringify({ type: "response", ok: true, reqId, data }));
  const err = (code, message) =>
    ws.send(
      JSON.stringify({ type: "response", ok: false, reqId, code, message })
    );

  if (cmd === "AUTH_REGISTER") {
    const [username, password, avatarId = "creature_slime"] = args;
    if (!username || !password) return err("ERR_BAD_ARGS", "Thiếu thông tin");
    if (mockState.users.some((u) => u.username === username)) {
      return err("ERR_EXISTS", "Tên đăng nhập đã tồn tại");
    }
    const user = {
      id: mockState.nextUserId++,
      username,
      password,
      avatarId,
    };
    mockState.users.push(user);
    return ok([String(user.id), user.username, user.avatarId]);
  }

  if (cmd === "AUTH_LOGIN") {
    const [username, password] = args;
    const user = mockState.users.find(
      (u) => u.username === username && u.password === password
    );
    if (!user) return err("ERR_AUTH", "Tên đăng nhập hoặc mật khẩu không đúng.");
    session.userId = user.id;
    if (!mockState.onlineSockets.has(user.id)) {
      mockState.onlineSockets.set(user.id, new Set());
    }
    mockState.onlineSockets.get(user.id).add(ws);
    return ok([String(user.id), user.username, user.avatarId]);
  }

  if (!session.userId) {
    return err("ERR_UNAUTHORIZED", "Chưa đăng nhập");
  }

  if (cmd === "TEAM_LIST") {
    const items = mockState.teams.map(
      (t) => `${t.id}:${t.name}:${t.leaderId}:${t.avatarId}:${t.members.length}`
    );
    return ok([String(items.length), ...items]);
  }

  if (cmd === "TEAM_CREATE") {
    const [name, avatarId = "creature_knight"] = args;
    if (!name || !name.trim()) return err("ERR_BAD_ARGS", "Thiếu tên đội");
    if (mockState.teams.some((t) => t.members.includes(session.userId))) {
      return err("ERR_TEAM_EXISTS", "Bạn đã ở trong một đội khác");
    }
    if (mockState.teams.some((t) => t.name.toLowerCase() === name.trim().toLowerCase())) {
      return err("ERR_TEAM_EXISTS", "Tên đội đã tồn tại");
    }
    const team = {
      id: mockState.nextTeamId++,
      name: name.trim(),
      leaderId: session.userId,
      avatarId,
      members: [session.userId],
    };
    mockState.teams.push(team);
    return ok([String(team.id), team.name, team.avatarId]);
  }

  if (cmd === "TEAM_DELETE") {
    const teamId = Number(args[0]);
    const idx = mockState.teams.findIndex((t) => t.id === teamId);
    if (idx < 0) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    const team = mockState.teams[idx];
    if (team.leaderId !== session.userId) {
      return err("ERR_FORBIDDEN", "Chỉ đội trưởng mới được xóa đội");
    }
    mockState.teams.splice(idx, 1);
    mockState.joinRequests = mockState.joinRequests.filter(
      (r) => r.teamId !== teamId
    );
    for (const uid of team.members) {
      if (uid !== session.userId) {
        sendMockPush(uid, "PUSH_TEAM_UPDATE", [String(teamId), "deleted"]);
      }
    }
    return ok([String(teamId)]);
  }

  if (cmd === "TEAM_MEMBERS") {
    const teamId = Number(args[0]);
    const team = mockState.teams.find((t) => t.id === teamId);
    if (!team) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    const items = team.members
      .map((uid) => mockState.users.find((u) => u.id === uid))
      .filter(Boolean)
      .map(
        (u) =>
          `${u.id}:${u.username}:${u.avatarId}:${u.id === team.leaderId ? 1 : 0}`
      );
    return ok([String(items.length), ...items]);
  }

  if (cmd === "TEAM_JOIN_REQ") {
    const teamId = Number(args[0]);
    const team = mockState.teams.find((t) => t.id === teamId);
    if (!team) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    if (mockState.teams.some((t) => t.members.includes(session.userId))) {
      return err("ERR_TEAM_EXISTS", "Bạn đã thuộc một đội rồi");
    }
    if (team.members.length >= 3) {
      return err("ERR_TEAM_FULL", "Đội đã đủ 3 thành viên");
    }
    if (
      mockState.joinRequests.some(
        (r) =>
          r.teamId === teamId &&
          r.userId === session.userId &&
          r.status === "pending"
      )
    ) {
      return err("ERR_TEAM_EXISTS", "Bạn đã gửi yêu cầu tới đội này rồi");
    }
    const user = mockState.users.find((u) => u.id === session.userId);
    const joinReq = {
      id: mockState.nextReqId++,
      teamId,
      userId: session.userId,
      status: "pending",
    };
    mockState.joinRequests.push(joinReq);
    sendMockPush(team.leaderId, "PUSH_JOIN_REQ", [
      String(joinReq.id),
      String(teamId),
      String(user.id),
      user.username,
      user.avatarId,
    ]);
    return ok([String(joinReq.id)]);
  }

  if (cmd === "TEAM_REQUESTS") {
    const teamId = Number(args[0]);
    const team = mockState.teams.find((t) => t.id === teamId);
    if (!team) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    if (team.leaderId !== session.userId) {
      return err("ERR_FORBIDDEN", "Chỉ đội trưởng mới xem được");
    }
    const items = mockState.joinRequests
      .filter((r) => r.teamId === teamId && r.status === "pending")
      .map((r) => {
        const u = mockState.users.find((x) => x.id === r.userId);
        return `${r.id}:${r.userId}:${u?.username || "user"}:${
          u?.avatarId || "creature_slime"
        }`;
      });
    return ok([String(items.length), ...items]);
  }

  if (cmd === "TEAM_JOIN_APPROVE") {
    const joinReqId = Number(args[0]);
    const req = mockState.joinRequests.find(
      (r) => r.id === joinReqId && r.status === "pending"
    );
    if (!req) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy yêu cầu");
    const team = mockState.teams.find((t) => t.id === req.teamId);
    if (!team || team.leaderId !== session.userId) {
      return err("ERR_FORBIDDEN", "Không có quyền duyệt");
    }
    if (team.members.length >= 3) {
      return err("ERR_TEAM_FULL", "Đội đã đủ 3 người");
    }
    if (mockState.teams.some((t) => t.members.includes(req.userId))) {
      return err("ERR_TEAM_EXISTS", "Người chơi đã vào đội khác");
    }
    team.members.push(req.userId);
    req.status = "approved";
    sendMockPush(req.userId, "PUSH_TEAM_UPDATE", [
      String(team.id),
      "approved",
    ]);
    return ok([String(team.id)]);
  }

  if (cmd === "TEAM_JOIN_REJECT") {
    const joinReqId = Number(args[0]);
    const req = mockState.joinRequests.find(
      (r) => r.id === joinReqId && r.status === "pending"
    );
    if (!req) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy yêu cầu");
    const team = mockState.teams.find((t) => t.id === req.teamId);
    if (!team || team.leaderId !== session.userId) {
      return err("ERR_FORBIDDEN", "Không có quyền từ chối");
    }
    req.status = "rejected";
    sendMockPush(req.userId, "PUSH_TEAM_UPDATE", [
      String(team.id),
      "rejected",
    ]);
    return ok([String(joinReqId)]);
  }

  if (cmd === "TEAM_LEAVE") {
    const teamId = Number(args[0]);
    const team = mockState.teams.find((t) => t.id === teamId);
    if (!team) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    if (team.leaderId === session.userId) {
      return err("ERR_FORBIDDEN", "Đội trưởng không thể rời đội, hãy xóa đội");
    }
    team.members = team.members.filter((id) => id !== session.userId);
    sendMockPush(team.leaderId, "PUSH_TEAM_UPDATE", [
      String(teamId),
      "member_left",
    ]);
    return ok([String(teamId)]);
  }

  if (cmd === "TEAM_KICK") {
    const teamId = Number(args[0]);
    const targetId = Number(args[1]);
    const team = mockState.teams.find((t) => t.id === teamId);
    if (!team) return err("ERR_TEAM_NOT_FOUND", "Không tìm thấy đội");
    if (team.leaderId !== session.userId || targetId === session.userId) {
      return err("ERR_FORBIDDEN", "Không có quyền xóa thành viên");
    }
    team.members = team.members.filter((id) => id !== targetId);
    sendMockPush(targetId, "PUSH_KICKED", [String(teamId)]);
    return ok([String(targetId)]);
  }

  return err("ERR_UNKNOWN_CMD", `Lệnh không hỗ trợ: ${cmd}`);
}

/* ======================== KHỞI ĐỘNG WEBSOCKET SERVER ======================== */
const wss = new WebSocketServer({ port: WS_PORT });
console.log(
  `[Gateway] WebSocket listening on ws://localhost:${WS_PORT} (${
    IS_MOCK ? "MOCK MODE" : `TCP -> ${TCP_HOST}:${TCP_PORT}`
  })`
);

wss.on("connection", (ws) => {
  if (IS_SUPABASE) {
    const session = { userId: null };
    ws.on("message", (raw) => {
      try {
        const msg = JSON.parse(raw.toString("utf8"));
        void handleSupabaseGatewayCommand(ws, session, msg);
      } catch {
        ws.send(
          JSON.stringify({
            type: "response",
            ok: false,
            reqId: "",
            code: "ERR_BAD_JSON",
            message: "JSON không hợp lệ",
          })
        );
      }
    });
    return;
  }

  if (IS_MOCK) {
    const session = { userId: null };
    ws.on("message", (raw) => {
      try {
        const msg = JSON.parse(raw.toString("utf8"));
        handleMockCommand(ws, session, msg);
      } catch {
        ws.send(
          JSON.stringify({
            type: "response",
            ok: false,
            reqId: "",
            code: "ERR_BAD_JSON",
            message: "JSON không hợp lệ",
          })
        );
      }
    });
    ws.on("close", () => {
      if (session.userId && mockState.onlineSockets.has(session.userId)) {
        mockState.onlineSockets.get(session.userId).delete(ws);
      }
    });
    return;
  }

  // Chế độ thật: mỗi client WebSocket = 1 kết nối TCP riêng tới Server C
  const tcp = new net.Socket();
  let buffer = "";

  tcp.connect(TCP_PORT, TCP_HOST, () => {
    console.log(`[Gateway] Connected TCP for client -> ${TCP_HOST}:${TCP_PORT}`);
  });

  tcp.on("data", (chunk) => {
    buffer += chunk.toString("utf8");
    let nlIdx;
    while ((nlIdx = buffer.indexOf("\n")) !== -1) {
      const line = buffer.slice(0, nlIdx).replace(/\r$/, "");
      buffer = buffer.slice(nlIdx + 1);
      if (line.length > 0 && ws.readyState === ws.OPEN) {
        ws.send(JSON.stringify(decodeServerLine(line)));
      }
    }
  });

  tcp.on("error", (err) => {
    console.error("[Gateway] TCP error:", err.message);
    if (ws.readyState === ws.OPEN) {
      ws.send(
        JSON.stringify({
          type: "push",
          cmd: "PUSH_GATEWAY_ERROR",
          data: [err.message],
        })
      );
      ws.close();
    }
  });

  tcp.on("close", () => {
    if (ws.readyState === ws.OPEN) ws.close();
  });

  ws.on("message", (raw) => {
    try {
      const msg = JSON.parse(raw.toString("utf8"));
      const line = encodeCommand(msg);
      if (!tcp.destroyed) tcp.write(line);
    } catch {
      ws.send(
        JSON.stringify({
          type: "response",
          ok: false,
          reqId: "",
          code: "ERR_BAD_JSON",
          message: "JSON không hợp lệ",
        })
      );
    }
  });

  ws.on("close", () => {
    if (!tcp.destroyed) tcp.end();
  });
});
