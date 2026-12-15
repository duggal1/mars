fn main() {
    if std::env::var("CARGO_CFG_TARGET_OS").unwrap()!="macos" {return}
    let dir=std::env::var("MARS_LIB").expect("Use ./build.sh to build the macOS objects first");
    println!("cargo:rerun-if-env-changed=MARS_LIB");
    println!("cargo:rerun-if-changed={dir}/libmarsnative.a");
    println!("cargo:rustc-link-search=native={dir}");
    for lib in ["marsnative","webp","sharpyuv"] {
        println!("cargo:rustc-link-lib=static={lib}");
    }
    for f in ["AppKit","Foundation","AVFoundation","CoreVideo","CoreMedia","QuartzCore","CoreGraphics","ImageIO","CoreImage","CoreAudio","AudioToolbox","Vision","Speech","EventKit","WebKit","ScreenCaptureKit","UserNotifications","UniformTypeIdentifiers","Accelerate","VideoToolbox"]{
        println!("cargo:rustc-link-lib=framework={f}");
    }
    println!("cargo:rustc-link-lib=objc");
    println!("cargo:rustc-link-lib=sqlite3");
}
