{
  description = "mk3-gui — Maschine MK3 GTK4 driver/config GUI (replaces mk3d)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
    in
    {
      packages.${system}.default = pkgs.stdenv.mkDerivation {
        pname = "mk3-gui";
        version = "0.1.0";
        src = ./.;
        # meson.build references ../mk3-core, which is outside this flake's
        # source tree; place it next to the unpacked source in the sandbox
        postUnpack = ''
          cp -r --no-preserve=mode ${../mk3-core} "$sourceRoot/../mk3-core"
        '';
        nativeBuildInputs = with pkgs; [ meson ninja pkg-config ];
        buildInputs = with pkgs; [ gtkmm4 alsa-lib jsoncpp ];
        meta = with pkgs.lib; {
          description = "Maschine MK3 GTK4 driver/config GUI (Wayland-first)";
          license = licenses.mit;
          platforms = platforms.linux;
        };
      };

      devShells.${system}.default = pkgs.mkShell {
        inputsFrom = [ self.packages.${system}.default ];
        packages = with pkgs; [ meson ninja pkg-config gcc ];
      };
    };
}
