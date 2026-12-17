# Test checklist

The original purple interface was reported working on the student's device. No independent hardware test of this public package was conducted. Treat the following as a repeatable acceptance procedure, not an assertion that every tag or reader passed.

1. With no card present, boot the device. Confirm that the display and joystick respond and the serial monitor reports NFC initialization.
2. SCAN a blank compatible lab tag. Confirm detection and return to the main menu. Keep other tags out of range.
3. WRITE a short text/URL to that blank test tag. Check the read-back result and confirm with an independent compatible reader when available.
4. COPY the same test tag. Confirm its record remains in STORAGE after power cycling.
5. Choose the record in STORAGE. With a second blank laboratory tag, run CLONE and VERIFY. Verify that the NDEF message matches and that the tags retain their own identifiers.
6. Test EMULATE with a compatible reader. An active target session alone is not proof that the reader decoded the NDEF payload.
7. On a registered test tag containing a known demo NDEF message, select ERASE and confirm independent read-back no longer returns the message.
8. Repeat operations only on authorized lab media. Do not test modification on real credentials.

## Limits

- The firmware handles selected ISO14443-A families; MIFARE Classic protected sectors may be unavailable. Classic diagnostics count up to 48 data blocks (sector trailers are not the payload).
- The NDEF implementation is deliberately restricted to simple text and URI records and limited size.
- A recorded UID or partial memory record is not a working access credential. CLONE copies eligible NDEF content, not manufacturer blocks or RF identity.
- Type 4 target mode is experimental; no claim of full Classic emulation or universal phone support.
- NVS stores locally observed UIDs and data. Do not upload serial dumps, flash images or NVS backups.
- Test media may be left partially written if power or contact fails. Keep the tag stationary; use a fresh authorized test tag if verification fails.
