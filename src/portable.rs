// The portable edition shares stdio transport, never the macOS grant database.
use base64::{engine::general_purpose::STANDARD, Engine};
use serde_json::{json, Value as V};
use std::{
    env, fs,
    io::{self, BufRead, Read},
    path::{Path, PathBuf},
    process::Command,
    thread,
    time::{SystemTime, UNIX_EPOCH},
};
mod protocol;
const MAX: u64 = 2_097_152;
const IMAGE_TYPE: &str = "image/png";
const INSTRUCTIONS:&str="Mars Desktop captures one screen per request. Use library to list saved PNGs and present with a returned id to open one in the desktop viewer.";
type Result<T> = std::result::Result<T, String>;
fn fail(_: &str, msg: &str, _: bool) -> V {
    json!({"error":msg,"ok":false})
}

fn library() -> Result<PathBuf> {
    let home = env::var_os(if cfg!(windows) { "USERPROFILE" } else { "HOME" })
        .ok_or("Missing home directory")?;
    let dir = PathBuf::from(home).join("Pictures").join("Mars");
    fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    Ok(dir)
}
fn valid(name: &str) -> bool {
    name.strip_prefix("mars-")
        .and_then(|n| n.strip_suffix(".png"))
        .is_some_and(|n| !n.is_empty() && n.bytes().all(|c| c.is_ascii_digit()))
}
#[cfg(windows)]
fn desktop(path: &Path, capture: bool) -> Result<()> {
    let code = if capture {
        include_str!("../integration/capture.ps1")
    } else {
        "$ErrorActionPreference='Stop';Start-Process -FilePath $env:MARS_PNG"
    };
    let status = Command::new("powershell.exe")
        .args(["-NoProfile", "-NonInteractive", "-Command", code])
        .env("MARS_PNG", path)
        .output()
        .map_err(|e| e.to_string())?;
    if status.status.success() {
        Ok(())
    } else {
        Err(String::from_utf8_lossy(&status.stderr).into_owned())
    }
}
#[cfg(not(windows))]
fn desktop(path: &Path, capture: bool) -> Result<()> {
    let mut cmd = if !capture {
        Command::new("xdg-open")
    } else if env::var_os("WAYLAND_DISPLAY").is_some() {
        Command::new("grim")
    } else {
        let mut c = Command::new("scrot");
        c.arg("-o");
        c
    };
    let result = cmd
        .arg(path)
        .output()
        .map_err(|e| format!("{:?}: {e}", cmd.get_program()))?;
    if result.status.success() {
        Ok(())
    } else {
        Err(String::from_utf8_lossy(&result.stderr).into_owned())
    }
}
fn operate(dir: &Path, op: &str, args: &V) -> Result<V> {
    match op {
        "library" => {
            let mut ids: Vec<_> = fs::read_dir(dir)
                .map_err(|e| e.to_string())?
                .flatten()
                .filter(|e| e.file_type().is_ok_and(|f| f.is_file()))
                .filter_map(|e| e.file_name().into_string().ok())
                .filter(|s| valid(s))
                .collect();
            ids.sort_unstable_by(|a, b| b.cmp(a));
            ids.truncate(100);
            Ok(json!({"items":ids}))
        }
        "capture" => {
            let stamp = SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .map_err(|e| e.to_string())?
                .as_nanos();
            let id = format!("mars-{stamp}.png");
            let path = dir.join(&id);
            fs::File::create_new(&path).map_err(|e| e.to_string())?;
            let result =
                desktop(&path, true).and_then(|_| fs::read(&path).map_err(|e| e.to_string()));
            let img = match result {
                Ok(bytes) if bytes.starts_with(b"\x89PNG\r\n\x1a\n") => bytes,
                other => {
                    let _ = fs::remove_file(path);
                    return Err(other.err().unwrap_or("No PNG captured".into()));
                }
            };
            Ok(json!({"id":id,"path":path,"_images":[STANDARD.encode(img)]}))
        }
        "present" => {
            let id = args["id"]
                .as_str()
                .filter(|s| valid(s))
                .ok_or("Expected a Mars PNG id")?;
            let path = dir.join(id);
            if !path.symlink_metadata().is_ok_and(|m| m.is_file()) {
                return Err("Unknown capture".into());
            }
            desktop(&path, false)?;
            Ok(json!({"id":id}))
        }
        _ => Err("Unknown tool".into()),
    }
}
fn rpc(v: &V) -> Result<V> {
    operate(&library()?, v["op"].as_str().unwrap_or(""), &v["args"])
}
fn main() {
    let args: Vec<_> = env::args().skip(1).collect();
    let res = match args.first().map(String::as_str) {
        Some("mcp") if args.get(1).is_some_and(|v| v == "--allow-screen") => {
            protocol::listen("mcp")
        }
        Some("capture" | "present" | "library") => {
            rpc(&json!({"op":args[0],"args":{"id":args.get(1)}})).map(|mut v| {
                v.as_object_mut().unwrap().remove("_images");
                println!("{v}")
            })
        }
        Some("tools") => {
            println!("{}", protocol::TOOLS);
            Ok(())
        }
        _ => {
            eprintln!("Mars Desktop | capture | library | present <id> | mcp --allow-screen");
            Ok(())
        }
    };
    if let Err(e) = res {
        eprintln!("Mars: {e}");
        std::process::exit(1)
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn listing_only_mars_png() {
        let dir = env::temp_dir().join(format!("mars-test-{}", std::process::id()));
        fs::create_dir(&dir).unwrap();
        for f in ["mars-123.png", "other.png"] {
            fs::write(dir.join(f), []).unwrap();
        }
        assert_eq!(
            operate(&dir, "library", &V::Null).unwrap()["items"],
            json!(["mars-123.png"])
        );
        assert!(operate(&dir, "present", &json!({"id":"../other.png"})).is_err());
        fs::remove_dir_all(dir).unwrap();
    }
}
