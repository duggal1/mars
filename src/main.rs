// println! aborts when the reader has gone, for example an agent that quit mid-call. Exit quietly instead.
macro_rules! emit{($($a:tt)*)=>{{
    use std::io::Write as _;
    if writeln!(std::io::stdout(),$($a)*).is_err(){std::process::exit(0)}
}}}
#[cfg(target_os = "macos")]
include!("macos.rs");

#[cfg(not(target_os = "macos"))]
include!("portable.rs");
