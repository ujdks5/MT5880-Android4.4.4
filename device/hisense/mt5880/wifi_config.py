#!/usr/bin/env python3
"""Generate a private, local WPA2-PSK file without logging the passphrase."""
import getpass
import hashlib
import os
from pathlib import Path

def save(ssid, password):
    if not (1 <= len(ssid) <= 32 and 8 <= len(password) <= 63):
        raise ValueError("Invalid SSID or WPA2 passphrase length")
    psk = hashlib.pbkdf2_hmac("sha1", password, ssid, 4096, 32)
    path = Path.home() / ".config" / "mt5880" / "wpa.conf"
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    os.umask(0o077)
    path.write_text("update_config=0\nap_scan=1\nnetwork={\n"
                    "    ssid=%s\n    psk=%s\n    key_mgmt=WPA-PSK\n"
                    "    proto=RSN\n    pairwise=CCMP\n    scan_ssid=1\n}\n"
                    % (ssid.hex(), psk.hex()))
    path.chmod(0o600)

if __name__ == "__main__":
    save(input("SSID: ").encode(), getpass.getpass("WPA2 passphrase: ").encode())
