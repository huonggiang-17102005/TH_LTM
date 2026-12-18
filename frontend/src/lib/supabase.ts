import { createClient, type SupabaseClient } from "@supabase/supabase-js"

const env = (import.meta as unknown as { env?: Record<string, string> }).env
const supabaseUrl = env?.VITE_SUPABASE_URL?.trim() || ""
const supabaseAnonKey = env?.VITE_SUPABASE_ANON_KEY?.trim() || ""

export const isSupabaseConfigured = Boolean(
  supabaseUrl &&
    supabaseAnonKey &&
    !supabaseUrl.includes("YOUR_PROJECT_ID") &&
    !supabaseAnonKey.includes("YOUR_SUPABASE_ANON_KEY")
)

export const supabase: SupabaseClient | null = isSupabaseConfigured
  ? createClient(supabaseUrl, supabaseAnonKey, {
      auth: {
        persistSession: true,
        autoRefreshToken: true,
      },
      realtime: {
        params: {
          eventsPerSecond: 10,
        },
      },
    })
  : null

/**
 * Tải file avatar lên Supabase Storage bucket "avatars" và cập nhật profiles.avatar_url
 */
export async function uploadAvatarFile(userId: string, file: File): Promise<string> {
  if (!supabase) {
    throw new Error("Supabase chưa được cấu hình (.env)")
  }
  const ext = file.name.split(".").pop() || "png"
  const path = `${userId}/avatar_${Date.now()}.${ext}`

  const { error: uploadError } = await supabase.storage
    .from("avatars")
    .upload(path, file, { upsert: true })

  if (uploadError) {
    throw new Error(uploadError.message)
  }

  const { data } = supabase.storage.from("avatars").getPublicUrl(path)
  const publicUrl = data.publicUrl

  const { error: updateError } = await supabase
    .from("profiles")
    .update({ avatar_url: publicUrl })
    .eq("id", userId)

  if (updateError) {
    throw new Error(updateError.message)
  }

  return publicUrl
}
