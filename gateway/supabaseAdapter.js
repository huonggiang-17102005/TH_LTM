import { createClient } from "@supabase/supabase-js";

const SUPABASE_URL = process.env.SUPABASE_URL || "";
const SUPABASE_KEY = process.env.SUPABASE_SERVICE_ROLE_KEY || "";

export const isSupabaseGatewayEnabled = Boolean(
  SUPABASE_URL &&
    SUPABASE_KEY &&
    !SUPABASE_URL.includes("YOUR_PROJECT_ID") &&
    !SUPABASE_KEY.includes("YOUR_SUPABASE_SERVICE_ROLE_KEY")
);

const supabase = isSupabaseGatewayEnabled
  ? createClient(SUPABASE_URL, SUPABASE_KEY, {
      auth: { persistSession: false, autoRefreshToken: false },
    })
  : null;

function toEmail(usernameOrEmail) {
  const clean = String(usernameOrEmail || "").trim();
  return clean.includes("@") ? clean : `${clean.toLowerCase()}@quizcastle.local`;
}

export async function handleSupabaseGatewayCommand(ws, session, msg) {
  const { reqId = "", cmd = "", args = [] } = msg;
  const ok = (data) =>
    ws.send(JSON.stringify({ type: "response", ok: true, reqId, data }));
  const err = (code, message) =>
    ws.send(
      JSON.stringify({ type: "response", ok: false, reqId, code, message })
    );

  if (!supabase) {
    return err("ERR_CONFIG", "Thiếu SUPABASE_URL hoặc SUPABASE_SERVICE_ROLE_KEY");
  }

  try {
    if (cmd === "AUTH_REGISTER") {
      const [username, password, avatarId = "creature_knight"] = args;
      if (!username || !password) return err("ERR_BAD_ARGS", "Thiếu thông tin");
      const { data, error } = await supabase.auth.admin.createUser({
        email: toEmail(username),
        password,
        email_confirm: true,
        user_metadata: { username: username.trim(), avatar_id: avatarId },
      });
      if (error || !data.user) return err("ERR_REGISTER", error?.message || "Lỗi đăng ký");
      return ok([data.user.id, username.trim(), avatarId]);
    }

    if (cmd === "AUTH_LOGIN") {
      const [username, password] = args;
      if (!username || !password) return err("ERR_BAD_ARGS", "Thiếu thông tin");
      const { data, error } = await supabase.auth.signInWithPassword({
        email: toEmail(username),
        password,
      });
      if (error || !data.user) return err("ERR_AUTH", error?.message || "Sai thông tin");
      session.userId = data.user.id;
      const { data: prof } = await supabase
        .from("profiles")
        .select("username, avatar_id")
        .eq("id", data.user.id)
        .maybeSingle();
      return ok([
        data.user.id,
        prof?.username || username.trim(),
        prof?.avatar_id || "creature_knight",
      ]);
    }

    if (cmd === "TEAM_LIST") {
      const { data: teams, error } = await supabase
        .from("teams")
        .select("id, name, leader_id, avatar_id, team_members(count)")
        .order("id", { ascending: true });
      if (error) return err("ERR_DB", error.message);
      const rows = (teams || []).map((t) => {
        const count = t.team_members?.[0]?.count ?? 0;
        return `${t.id}:${t.name}:${t.leader_id}:${t.avatar_id}:${count}`;
      });
      return ok([String(rows.length), ...rows]);
    }

    if (cmd === "TEAM_MEMBERS") {
      const teamId = Number(args[0]);
      const { data: team } = await supabase
        .from("teams")
        .select("leader_id")
        .eq("id", teamId)
        .maybeSingle();
      const { data: members, error } = await supabase
        .from("team_members")
        .select("user_id, profiles(username, avatar_id)")
        .eq("team_id", teamId);
      if (error) return err("ERR_DB", error.message);
      const rows = (members || []).map((m) => {
        const isLeader = team && m.user_id === team.leader_id ? "1" : "0";
        return `${m.user_id}:${m.profiles?.username || "player"}:${
          m.profiles?.avatar_id || "creature_slime"
        }:${isLeader}`;
      });
      return ok([String(rows.length), ...rows]);
    }

    if (cmd === "TEAM_CREATE") {
      if (!session.userId) return err("ERR_AUTH", "Chưa đăng nhập");
      const [name, avatarId = "creature_knight"] = args;
      const { data: team, error: tErr } = await supabase
        .from("teams")
        .insert({ name: String(name).trim(), leader_id: session.userId, avatar_id: avatarId })
        .select("id")
        .single();
      if (tErr) return err("ERR_DB", tErr.message);
      await supabase
        .from("team_members")
        .insert({ team_id: team.id, user_id: session.userId });
      return ok([String(team.id)]);
    }

    return err("ERR_UNSUPPORTED", `Chưa hỗ trợ lệnh ${cmd} qua Supabase Gateway`);
  } catch (e) {
    return err("ERR_INTERNAL", e instanceof Error ? e.message : "Lỗi nội bộ");
  }
}
