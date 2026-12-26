import net from "node:net";
import os from "node:os";
import path from "node:path";
import fs from "node:fs";
import { spawn } from "node:child_process";
import { performance } from "node:perf_hooks";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const require = createRequire(import.meta.url);
const { WebSocket } = require("../gateway/node_modules/ws");

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, "..");
const SERVER_BIN = path.join(ROOT, process.platform === "win32" ? "quiz_server_stub.exe" : "quiz_server_stub");
const GATEWAY_SCRIPT = path.join(ROOT, "gateway", "index.js");
const TMP_CWD = path.join(os.tmpdir(), "quiz-castle-loadtest");
fs.mkdirSync(TMP_CWD, { recursive: true });

const CASTLE_ANSWERS = [2, 3, 4, 1]; // Match server/castle.c question rotation

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
}

function waitForPort(port, host = "127.0.0.1", timeoutMs = 5000) {
  const deadline = Date.now() + timeoutMs;
  return new Promise((resolve, reject) => {
    const tryConnect = () => {
      const s = net.createConnection({ host, port }, () => {
        s.destroy();
        resolve();
      });
      s.on("error", () => {
        s.destroy();
        if (Date.now() > deadline) return reject(new Error(`Port ${port} not ready`));
        setTimeout(tryConnect, 50);
      });
    };
    tryConnect();
  });
}

async function startServer(tcpPort) {
  if (!fs.existsSync(SERVER_BIN)) {
    throw new Error(`Missing server binary: ${SERVER_BIN}. Run 'make quiz_server_stub' first.`);
  }
  const proc = spawn(SERVER_BIN, [String(tcpPort)], {
    cwd: TMP_CWD,
    stdio: ["ignore", "pipe", "pipe"],
  });
  proc.stdout.resume();
  proc.stderr.resume();
  await waitForPort(tcpPort);
  return proc;
}

async function startGateway(wsPort, tcpPort) {
  const proc = spawn(process.execPath, [GATEWAY_SCRIPT], {
    cwd: ROOT,
    env: { ...process.env, WS_PORT: String(wsPort), TCP_HOST: "127.0.0.1", TCP_PORT: String(tcpPort) },
    stdio: ["ignore", "pipe", "pipe"],
  });
  proc.stdout.resume();
  proc.stderr.resume();
  await waitForPort(wsPort);
  return proc;
}

async function stopProc(proc) {
  if (!proc || proc.killed || proc.exitCode !== null) return;
  proc.kill();
  await Promise.race([
    new Promise((r) => proc.once("exit", r)),
    sleep(500),
  ]);
}

class TcpClient {
  constructor(port) {
    this.port = port;
    this.sock = null;
    this.buf = "";
    this.seq = 1;
    this.pending = new Map();
    this.pushes = 0;
  }

  connect() {
    return new Promise((resolve, reject) => {
      const sock = net.createConnection({ host: "127.0.0.1", port: this.port }, () => resolve());
      this.sock = sock;
      sock.setNoDelay(true);
      sock.on("data", (chunk) => {
        this.buf += chunk.toString("utf8");
        let idx;
        while ((idx = this.buf.indexOf("\n")) !== -1) {
          const line = this.buf.slice(0, idx).replace(/\r$/, "");
          this.buf = this.buf.slice(idx + 1);
          if (!line) continue;
          const parts = line.split("|");
          if (parts[0].startsWith("PUSH_")) {
            this.pushes++;
            continue;
          }
          const reqId = parts[1];
          const item = this.pending.get(reqId);
          if (item) {
            this.pending.delete(reqId);
            clearTimeout(item.timer);
            const latencyMs = performance.now() - item.start;
            item.resolve({
              ok: parts[0] === "OK",
              code: parts[0] === "ERR" ? parts[2] : null,
              data: parts.slice(2),
              raw: line,
              latencyMs,
            });
          }
        }
      });
      sock.on("error", (err) => {
        for (const [, item] of this.pending) {
          clearTimeout(item.timer);
          item.reject(err);
        }
        this.pending.clear();
        reject(err);
      });
    });
  }

  send(cmd, args = [], timeoutMs = 10000) {
    const reqId = `r${this.seq++}`;
    const line = [cmd, reqId, ...args].join("|") + "\n";
    return new Promise((resolve, reject) => {
      const start = performance.now();
      const timer = setTimeout(() => {
        this.pending.delete(reqId);
        reject(new Error(`TCP timeout on ${cmd}`));
      }, timeoutMs);
      this.pending.set(reqId, { resolve, reject, start, timer });
      this.sock.write(line);
    });
  }

  close() {
    if (this.sock && !this.sock.destroyed) this.sock.destroy();
  }
}

class WsLoadClient {
  constructor(wsPort) {
    this.url = `ws://127.0.0.1:${wsPort}`;
    this.ws = null;
    this.seq = 1;
    this.pending = new Map();
    this.pushes = 0;
  }

  connect() {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(this.url);
      this.ws = ws;
      ws.once("open", () => resolve());
      ws.once("error", reject);
      ws.on("message", (raw) => {
        const msg = JSON.parse(raw.toString("utf8"));
        if (msg.type === "push") {
          this.pushes++;
          return;
        }
        if (msg.type === "response") {
          const item = this.pending.get(msg.reqId);
          if (item) {
            this.pending.delete(msg.reqId);
            clearTimeout(item.timer);
            const latencyMs = performance.now() - item.start;
            item.resolve({
              ok: msg.ok,
              code: msg.ok ? null : msg.code,
              data: msg.data || [],
              latencyMs,
            });
          }
        }
      });
    });
  }

  send(cmd, args = [], timeoutMs = 10000) {
    const reqId = `w${this.seq++}`;
    return new Promise((resolve, reject) => {
      const start = performance.now();
      const timer = setTimeout(() => {
        this.pending.delete(reqId);
        reject(new Error(`WS timeout on ${cmd}`));
      }, timeoutMs);
      this.pending.set(reqId, { resolve, reject, start, timer });
      this.ws.send(JSON.stringify({ reqId, cmd, args: args.map(String) }));
    });
  }

  close() {
    if (this.ws && this.ws.readyState <= WebSocket.OPEN) this.ws.close();
  }
}

function summarize(name, clientsCount, latencies, errors, durationMs) {
  latencies.sort((a, b) => a - b);
  const total = latencies.length + errors;
  const avg = latencies.length ? latencies.reduce((a, b) => a + b, 0) / latencies.length : 0;
  const pct = (p) => (latencies.length ? latencies[Math.min(latencies.length - 1, Math.floor(latencies.length * p))] : 0);
  const rps = durationMs > 0 ? (latencies.length / (durationMs / 1000)) : 0;
  return {
    Scenario: name,
    Clients: clientsCount,
    Requests: total,
    Errors: errors,
    RPS: Number(rps.toFixed(1)),
    "Avg(ms)": Number(avg.toFixed(2)),
    "P95(ms)": Number(pct(0.95).toFixed(2)),
    "P99(ms)": Number(pct(0.99).toFixed(2)),
    "Max(ms)": Number(pct(1.0).toFixed(2)),
  };
}

async function runThroughputLevel({ label, mode, clientCount, reqsPerClient, tcpPort, wsPort }) {
  const server = await startServer(tcpPort);
  const gateway = mode === "ws" ? await startGateway(wsPort, tcpPort) : null;
  const clients = [];

  try {
    // 1. Connect all clients concurrently
    for (let i = 0; i < clientCount; i++) {
      clients.push(mode === "ws" ? new WsLoadClient(wsPort) : new TcpClient(tcpPort));
    }
    await Promise.all(clients.map((c) => c.connect()));

    // 2. Register & login all clients concurrently
    await Promise.all(clients.map(async (c, i) => {
      const uname = `lt_u${i + 1}`;
      const r1 = await c.send("AUTH_REGISTER", [uname, "123456", "creature_knight"]);
      if (!r1.ok) throw new Error(`Register failed for ${uname}: ${r1.code}`);
      const r2 = await c.send("AUTH_LOGIN", [uname, "123456"]);
      if (!r2.ok) throw new Error(`Login failed for ${uname}: ${r2.code}`);
    }));

    // 3. Form up to 10 teams (MAX_TEAMS = 10, up to 3 players/team = 30 active match players)
    const teamCount = Math.min(10, Math.max(2, Math.ceil(Math.min(clientCount, 30) / 3)));
    const inMatch = new Set();
    const teamLeaders = [];
    for (let t = 0; t < teamCount; t++) {
      const res = await clients[t].send("TEAM_CREATE", [`Team_${t + 1}`, "creature_knight"]);
      if (!res.ok) throw new Error(`TEAM_CREATE failed: ${res.code}`);
      teamLeaders.push({ teamId: Number(res.data[0]), leader: clients[t] });
      inMatch.add(t);
    }

    // Add extra players (up to 30 total) into those teams via join request + approve
    for (let idx = teamCount; idx < Math.min(clientCount, teamCount * 3); idx++) {
      const target = teamLeaders[idx % teamCount];
      const jr = await clients[idx].send("TEAM_JOIN_REQ", [target.teamId]);
      if (!jr.ok) throw new Error(`TEAM_JOIN_REQ failed: ${jr.code}`);
      const ap = await target.leader.send("TEAM_JOIN_APPROVE", [jr.data[0]]);
      if (!ap.ok) throw new Error(`TEAM_JOIN_APPROVE failed: ${ap.code}`);
      inMatch.add(idx);
    }

    // Start live match
    const ms = await teamLeaders[0].leader.send("MATCH_START");
    if (!ms.ok) throw new Error(`MATCH_START failed: ${ms.code}`);

    // 4. Hammer server concurrently
    const matchWorkload = [
      ["MAP_INFO", []],
      ["CASTLE_INFO", ["1"]],
      ["MINE_QUESTION", ["1", "1"]],
      ["RES_LIST", []],
      ["INVENTORY", []],
    ];
    const lobbyWorkload = [
      ["TEAM_LIST", []],
      ["TEAM_MEMBERS", ["1"]],
      ["INVITE_LIST", []],
      ["PING", []],
    ];

    const latencies = [];
    let errors = 0;
    const t0 = performance.now();

    await Promise.all(clients.map(async (c, idx) => {
      const cmds = inMatch.has(idx) ? matchWorkload : lobbyWorkload;
      for (let k = 0; k < reqsPerClient; k++) {
        const [cmd, args] = cmds[(idx + k) % cmds.length];
        try {
          const res = await c.send(cmd, args);
          if (!res.ok) errors++;
          else latencies.push(res.latencyMs);
        } catch {
          errors++;
        }
      }
    }));

    const durationMs = performance.now() - t0;
    return summarize(label, clientCount, latencies, errors, durationMs);
  } finally {
    for (const c of clients) c.close();
    await stopProc(gateway);
    await stopProc(server);
  }
}

async function runCastleRaceStress({ tcpPort, teamCount = 10, rounds = 5 }) {
  const server = await startServer(tcpPort);
  const clients = [];
  try {
    for (let i = 0; i < teamCount; i++) clients.push(new TcpClient(tcpPort));
    await Promise.all(clients.map((c) => c.connect()));

    for (let i = 0; i < teamCount; i++) {
      const u = `race_u${i + 1}`;
      const r1 = await clients[i].send("AUTH_REGISTER", [u, "123456", "creature_knight"]);
      const r2 = await clients[i].send("AUTH_LOGIN", [u, "123456"]);
      const r3 = await clients[i].send("TEAM_CREATE", [`RaceTeam_${i + 1}`, "creature_knight"]);
      if (!r1.ok || !r2.ok || !r3.ok) throw new Error(`Setup failed for ${u}`);
    }

    const startRes = await clients[0].send("MATCH_START");
    if (!startRes.ok) throw new Error(`MATCH_START failed: ${startRes.code}`);

    let ownerIdx = -1;
    let totalAttempts = 0;
    let totalWins = 0;
    let totalStale = 0;
    let unexpectedErrors = 0;
    const latencies = [];
    const t0 = performance.now();

    for (let round = 0; round < rounds; round++) {
      const challengers = clients
        .map((c, idx) => ({ c, idx }))
        .filter(({ idx }) => idx !== ownerIdx);

      // All challengers read the same castle question & revision
      const qResults = await Promise.all(challengers.map(({ c }) => c.send("CASTLE_QUESTION", ["1"])));
      const rev = qResults[0].data[0];
      if (!qResults.every((r) => r.ok && r.data[0] === rev)) {
        throw new Error(`Round ${round + 1}: inconsistent CASTLE_QUESTION responses`);
      }

      const answer = String(CASTLE_ANSWERS[round % CASTLE_ANSWERS.length]);

      // All challengers fire CASTLE_CAPTURE simultaneously!
      const results = await Promise.all(
        challengers.map(({ c, idx }) =>
          c.send("CASTLE_CAPTURE", ["1", rev, answer]).then((res) => ({ idx, res }))
        )
      );

      let roundWinners = 0;
      let roundWinnerIdx = -1;
      for (const { idx, res } of results) {
        totalAttempts++;
        latencies.push(res.latencyMs);
        if (res.ok) {
          roundWinners++;
          roundWinnerIdx = idx;
          totalWins++;
        } else if (res.code === "STALE_CASTLE") {
          totalStale++;
        } else {
          unexpectedErrors++;
          console.error(`Unexpected error in round ${round + 1}: team=${idx + 1} code=${res.code}`);
        }
      }

      if (roundWinners !== 1) {
        throw new Error(`RACE CONDITION FAILURE on round ${round + 1}: expected 1 winner, got ${roundWinners}`);
      }
      ownerIdx = roundWinnerIdx;

      // Verify server state matches the single winner
      const info = await clients[ownerIdx].send("CASTLE_INFO", ["1"]);
      if (!info.ok || Number(info.data[0]) !== ownerIdx + 1 || Number(info.data[1]) !== Number(rev) + 1) {
        throw new Error(`State mismatch after round ${round + 1}: ${info.raw}`);
      }
    }

    const durationMs = performance.now() - t0;
    return {
      summary: summarize(`Race Castle (${rounds}r)`, teamCount, latencies, unexpectedErrors, durationMs),
      totalAttempts,
      totalWins,
      totalStale,
      unexpectedErrors,
    };
  } finally {
    for (const c of clients) c.close();
    await stopProc(server);
  }
}

async function main() {
  console.log("=== QUIZ CASTLE LOAD TEST SUITE ===");
  const rows = [];

  // 1. Direct TCP load scaling: 10 -> 30 -> 50 -> 100 concurrent clients
  for (const [idx, n] of [10, 30, 50, 100].entries()) {
    const reqs = n >= 100 ? 40 : 50;
    const row = await runThroughputLevel({
      label: `TCP Direct (${n}c)`,
      mode: "tcp",
      clientCount: n,
      reqsPerClient: reqs,
      tcpPort: 19200 + idx,
    });
    rows.push(row);
  }

  // 2. Gateway WebSocket load scaling: 10 -> 30 -> 50 concurrent WS clients
  for (const [idx, n] of [10, 30, 50].entries()) {
    const row = await runThroughputLevel({
      label: `Gateway WS (${n}c)`,
      mode: "ws",
      clientCount: n,
      reqsPerClient: 40,
      tcpPort: 19220 + idx,
      wsPort: 18220 + idx,
    });
    rows.push(row);
  }

  // 3. Castle capture concurrency / race condition stress test (Person D)
  const race = await runCastleRaceStress({ tcpPort: 19240, teamCount: 10, rounds: 5 });
  rows.push(race.summary);

  console.table(rows);
  console.log(
    `[RACE CHECK] ${race.totalAttempts} concurrent CASTLE_CAPTURE attempts across 5 rounds -> ` +
    `${race.totalWins} winners (expected 5), ${race.totalStale} STALE_CASTLE rejections, ` +
    `${race.unexpectedErrors} unexpected errors.`
  );

  const totalErrors = rows.reduce((sum, r) => sum + r.Errors, 0);
  if (totalErrors > 0 || race.totalWins !== 5 || race.unexpectedErrors !== 0) {
    console.error("[FAIL] Load test detected errors!");
    process.exit(1);
  }
  console.log("[PASS] All TCP, WebSocket Gateway, and Castle Concurrency Load Tests passed with 0 errors!");
}

main().catch((err) => {
  console.error("[FAIL]", err);
  process.exit(1);
});
