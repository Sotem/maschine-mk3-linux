{
  description = "maschine-mk3 — Linux kernel driver and GTK4 GUI for the Native Instruments Maschine MK3";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/c555305170f8bdcc9d420912c04cdf3d6d61d08c";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };

      mk3-driver = pkgs.linuxPackages.callPackage
        ({ stdenv, kmod, pahole, kernel, lib }:
          let
            kernelDev = "${kernel.dev}/lib/modules/${kernel.modDirVersion}/build";
          in
          stdenv.mkDerivation {
            pname = "mk3-driver";
            version = "0.1.0";
            src = ./mk3-driver;
            nativeBuildInputs = [ kmod pahole ] ++ kernel.moduleBuildDependencies;
            hardeningDisable = [ "pic" "fortify" ];
            postUnpack = ''
              rm -f "$sourceRoot/mk3-core"
              cp -r --no-preserve=mode ${./mk3-core} "$sourceRoot/mk3-core"
            '';
            buildFlags = [ "KERNEL_DEV=${kernelDev}" ] ++ kernel.commonMakeFlags;
            installTargets = [ "modules_install" ];
            installFlags = [
              "KERNEL_DEV=${kernelDev}"
              "INSTALL_MOD_PATH=${placeholder "out"}"
            ] ++ kernel.commonMakeFlags;
            postInstall = ''
              install -Dm444 99-mk3-driver.rules "$out/lib/udev/rules.d/99-mk3-driver.rules"
              rm -f "$out/lib/modules/${kernel.modDirVersion}"/modules.*
            '';
            meta = with lib; {
              description = "Maschine MK3 kernel module (HID control surface, ALSA/rawmidi, USB-MIDI, sysfs config)";
              license = licenses.mit;
              platforms = platforms.linux;
            };
          })
        { pahole = pkgs.pahole; };

      mk3-gui = pkgs.stdenv.mkDerivation {
        pname = "mk3-gui";
        version = "0.1.0";
        src = ./mk3-gui;
        postUnpack = ''
          cp -r --no-preserve=mode ${./mk3-core} "$sourceRoot/../mk3-core"
        '';
        nativeBuildInputs = with pkgs; [ meson ninja pkg-config ];
        buildInputs = with pkgs; [ gtkmm4 alsa-lib jsoncpp ];
        meta = with pkgs.lib; {
          description = "Maschine MK3 GTK4 driver/config GUI (Wayland-first)";
          license = licenses.mit;
          platforms = platforms.linux;
        };
      };
    in
    {
      packages.${system} = {
        inherit mk3-driver mk3-gui;
        default = mk3-driver;
      };

      nixosModules.maschine-mk3 = import ./nixos-module.nix { inherit self; };
      nixosModules.default = self.nixosModules.maschine-mk3;

      devShells.${system}.default = pkgs.mkShell {
        inputsFrom = [ mk3-gui ];
        packages = with pkgs; [ meson ninja pkg-config gcc gnumake kmod pahole ];
        KERNEL_DEV = "${pkgs.linuxPackages.kernel.dev}/lib/modules/${pkgs.linuxPackages.kernel.modDirVersion}/build";
      };
    };
}
