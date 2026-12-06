{ self }:
{ config, lib, pkgs, ... }:
let
  cfg = config.services.maschine-mk3;
in
{
  options.services.maschine-mk3 = {
    enable = lib.mkEnableOption "Maschine MK3 kernel driver and GTK4 GUI";

    package = lib.mkOption {
      type = lib.types.package;
      default = self.packages.${pkgs.system}.mk3-driver;
      description = "mk3 kernel module package.";
    };

    guiPackage = lib.mkOption {
      type = lib.types.package;
      default = self.packages.${pkgs.system}.mk3-gui;
      description = "mk3-gui desktop application package.";
    };
  };

  config = lib.mkIf cfg.enable {
    boot.extraModulePackages = [
      (cfg.package.override { kernel = config.boot.kernelPackages.kernel; })
    ];
    services.udev.packages = [ cfg.package ];
    environment.systemPackages = [ cfg.guiPackage ];
  };
}
