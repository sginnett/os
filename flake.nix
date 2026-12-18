{
  description = "OS development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
    mpaland-printf = {
      url = "github:mpaland/printf";
      flake = false;
    };
    dtc = {
      url = "github:dgibson/dtc";
      flake = false;
    };
  };

  outputs = { self, nixpkgs, flake-utils, mpaland-printf, dtc }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
        llvm = pkgs.llvmPackages_latest;

        mpaland-printf-src = pkgs.stdenvNoCC.mkDerivation {
          pname = "mpaland-printf";
          version = mpaland-printf.shortRev or mpaland-printf.rev;
          src = mpaland-printf;

          dontConfigure = true;
          dontBuild = true;

          installPhase = ''
            mkdir -p $out
            cp -r . $out/
          '';
        };

        dtc-src = pkgs.stdenvNoCC.mkDerivation {
          pname = "dtc-libfdt";
          version = dtc.shortRev or dtc.rev;
          src = dtc;

          dontConfigure = true;
          dontBuild = true;

          installPhase = ''
            mkdir -p $out
            cp -r . $out/
          '';
        };
      in
      {
        devShells.default = pkgs.mkShell.override { stdenv = llvm.stdenv; } {
          packages = with pkgs; [
            # Compiler and Tooling
            llvmPackages_latest.clang-unwrapped
            llvmPackages_latest.clang-tools
            llvmPackages_latest.lld
            lldb

            # Build Systems
            gnumake
            bear

            # Emulation
            qemu
          ];

          # Path to the vendored mpaland/printf source, for #include and build rules.
          MPALAND_PRINTF_DIR = "${mpaland-printf-src}";

          # Path to the vendored dtc libfdt source, for #include and build rules.
          LIBFDT_DIR = "${dtc-src}/libfdt";
        };
      });
}
