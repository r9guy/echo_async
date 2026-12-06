# echo_async

POSIX/C11 TCP echo server for Zephyr RTOS (4.5.0+), configured for the Microchip EVB-LAN9255 (`evb_lan9255_atmel/same53j20a`) with the `lan8720_phy` Ethernet shield and `cdc-acm-console` USB serial shell.

## Overview

- Listens on TCP port `4242` (`INADDR_ANY`) using POSIX sockets (`CONFIG_POSIX_AEP_CHOICE_PSE53=y`, C11 in [CMakeLists.txt](./CMakeLists.txt)).
- Waits for USB CDC ACM DTR (`wait_for_usb_cdc()` in [src/main.c](./src/main.c)) before printing the startup banner and entering the `accept()` loop, preventing early `printf()` truncation during USB enumeration.
- Starts DHCPv4 automatically via Kconfig (`CONFIG_NET_CONFIG_SETTINGS=y`, `CONFIG_NET_CONFIG_NEED_IPV4=n`, `CONFIG_NET_CONFIG_INIT_TIMEOUT=0` in [prj.conf](./prj.conf)) without blocking `main()`, with IPv4 Link-Local Auto-IP (`169.254.x.x`) fallback enabled (`CONFIG_NET_IPV4_AUTO=y`).
- Enables Zephyr's network shell (`net iface`, `net ping`, etc.) over USB CDC ACM with a dedicated CDC ACM workqueue (`CONFIG_USBD_CDC_ACM_WORKQUEUE=y`), a 256-byte shell TX ring buffer, and a 2048-byte system workqueue stack.
- Configures the `lan8720_phy` MAC address from Kconfig (`CONFIG_LAN8720_PHY_MAC_STATIC=y`, default `02:00:00:92:55:01`; configurable in menuconfig under `LAN8720 RMII Ethernet PHY`).

> **Headless operation:** `wait_for_usb_cdc()` blocks until a host serial terminal opens the USB CDC ACM port (DTR asserted). If you plan to run without a USB console attached, remove or add a timeout to `wait_for_usb_cdc()` in [src/main.c](./src/main.c).

## Building and Flashing

This application expects `zephyr-lan925x-boards` in `BOARD_ROOT`:

```bash
west build -b evb_lan9255_atmel/same53j20a -S cdc-acm-console -- \
  -DBOARD_ROOT=/path/to/zephyr-lan925x-boards \
  -DSHIELD=lan8720_phy

west flash --runner openocd
```

If building through Zephyr Workbench, build and flash the active `primary` configuration directly.

## Console and Networking

1. Connect both the board's **USB** port (CDC ACM console/shell) and **Ethernet** port (RMII `lan8720_phy`), then open the enumerated USB serial port (`115200` baud).
2. You should see:

   ```text
   *** Booting Zephyr OS build v4.5.0 ***

   uart:~$ TCP Echo Server listening on port 4242...
   ```

3. Inspect interface status and assigned IPv4 address from the Zephyr shell:

   ```text
   uart:~$ net iface
   ```

4. Test connectivity from the board:

   ```text
   uart:~$ net ping -c 3 <host-ip>
   ```

   > **Windows note:** If PC-to-board ping succeeds but `net ping` from the board times out, check whether Windows classifies the Ethernet link as `Public` (`Unidentified network`), which blocks inbound ICMPv4 Echo Requests by default.

## Testing TCP Echo

Connect to the board's IPv4 address on port `4242` from your PC (for example with `nc` or Python) and send any text—the server echoes it back until the client closes the connection:

```bash
python -c "import socket; s=socket.create_connection(('192.168.2.3', 4242)); s.sendall(b'hello\n'); print(s.recv(1024)); s.close()"
```

## Project Layout

- [CMakeLists.txt](./CMakeLists.txt) — Zephyr application build definition (`C11`)
- [prj.conf](./prj.conf) — Kconfig settings (POSIX, DHCPv4/net_config, CDC ACM shell, `lan8720_phy` MAC choice)
- [src/main.c](./src/main.c) — USB CDC DTR wait helper and POSIX TCP echo server
- [boards/](./boards) — Optional board-specific configuration directory
