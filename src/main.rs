#[cfg(target_os = "macos")]
include!("macos.rs");

#[cfg(not(target_os = "macos"))]
include!("portable.rs");
