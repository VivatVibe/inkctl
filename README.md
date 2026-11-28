# inkctl

![inkctl screenshot](docs/screenshot.png)

A lightweight Omarchy desktop and CLI utility for controlling and maintaining Wi-Fi Epson inkjet printers (tested with Epson L385 on ARM64/aarch64) directly over CUPS without `sudo` or x86-only drivers.

## Features

- **Printer & Queue Status**: Reads printers, status (`Idle`, `Printing`, `Error`), and active queue jobs via CUPS (`lpstat -p -d`, `lpstat -o`), with one-click job cancellation (`cancel <job-id>`).
- **Wi-Fi ESC/P2 Maintenance**:
  - **Nozzle Check**: Sends the Gutenprint `escputil` ESC/P2 `REMOTE1` nozzle check sequence over `lp -d <printer> -o raw`.
  - **Head Cleaning**: Confirms before running (to avoid accidental ink usage), sends the `REMOTE1` `CH` command, and reminds you to wait until the printer Power light stops flashing.
  - **Print Test Page**: Prints `/usr/share/cups/data/testprint`.
- **Quick Print Defaults**: Reads options from `lpoptions -p <printer> -l` (Paper Size, Print Quality, Color/Mono) and saves user defaults with `lpoptions -p <printer> -o ...`.
- **Quick Links**: Discovers the printer's web config URL via Avahi mDNS (with `http://EPSON8B5011.local/` fallback) and links to CUPS (`http://localhost:631/printers/<printer>`).
- **Omarchy Native**: Built with C++17 and Qt Quick 6 (`qmake6` + `make`), follows the Omarchy theme accent and Hyprland corner rounding live, and supports English and Thai (`~/.config/omarchy/language`).

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `N` | Run nozzle check |
| `C` | Run head cleaning (with confirmation) |
| `T` | Print CUPS / Omarchy test page |
| `R` / `Space` | Refresh printer status and queue |
| `W` | Open printer web config |
| `U` | Open CUPS printer page |
| `?` | Show or hide keyboard shortcuts |
| `Esc` | Close active dialog |
| `Q` | Quit `inkctl` (prompts if print defaults are unsaved) |

## CLI Usage

```sh
inkctl status --json
inkctl nozzle [-p Epson_L385] [--json]
inkctl clean  [-p Epson_L385] [--json]
inkctl testpage [-p Epson_L385] [--json]
```

## Build, Test, Install

```sh
./bin/build
./bin/test
./bin/install
```

## License

MIT — see [LICENSE](LICENSE).
