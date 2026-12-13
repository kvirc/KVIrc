class Kvirc < Formula
  desc "Qt-based IRC client"
  homepage "https://www.kvirc.net/"
  url "https://github.com/kvirc/KVIrc.git",
      tag:      "5.2.10",
      revision: "da51856403a84cb93a3b978e094e990b5bfee749"
  license "GPL-2.0-or-later"
  head "https://github.com/kvirc/KVIrc.git", branch: "master"

  livecheck do
    url :stable
    regex(/^v?(\d+(?:\.\d+)+)$/i)
  end

  depends_on "cmake" => :build
  depends_on "pkgconf" => :build
  depends_on "enchant"
  depends_on "openssl@3"
  depends_on "qt5compat" # 5.2.10 still needs Core5Compat; master no longer does
  depends_on "qtbase"
  depends_on "qtmultimedia"
  depends_on "qtsvg"

  uses_from_macos "zlib"

  def install
    # Don't bake Homebrew's compiler shim path into the build info in libkvilib
    inreplace "CMakeLists.txt",
              "set(CMAKE_KVIRC_BUILD_COMPILER ${CMAKE_CXX_COMPILER})",
              "set(CMAKE_KVIRC_BUILD_COMPILER #{ENV.cxx})"

    args = %w[
      -DWANT_KDE=OFF
      -DWANT_PERL=OFF
      -DWANT_PHONON=OFF
      -DWANT_PYTHON=OFF
      -DWANT_QTWEBENGINE=OFF
    ]
    # On macOS KVIrc always installs into <build>/KVIrc.app, ignoring the prefix.
    # libkvilib goes to Contents/Frameworks, so point the binary and the modules there.
    # On Linux it is a normal install into the prefix, with libkvilib in lib/.
    args << if OS.mac?
      "-DCMAKE_INSTALL_RPATH=@executable_path/../Frameworks"
    else
      "-DCMAKE_INSTALL_RPATH=#{lib}"
    end
    system "cmake", "-S", ".", "-B", "build", *args, *std_cmake_args
    system "cmake", "--build", "build"
    system "cmake", "--install", "build"

    return unless OS.mac?

    prefix.install "build/KVIrc.app"
    bin.write_exec_script prefix/"KVIrc.app/Contents/MacOS/kvirc"
  end

  def caveats
    return unless OS.mac?

    <<~EOS
      KVIrc.app was installed to:
        #{opt_prefix}/KVIrc.app

      To launch it from Finder, Launchpad or Spotlight, link it into /Applications:
        ln -sf #{opt_prefix}/KVIrc.app /Applications/KVIrc.app
    EOS
  end

  test do
    assert_match "KVIrc", shell_output("#{bin}/kvirc --version 2>&1")
  end
end
