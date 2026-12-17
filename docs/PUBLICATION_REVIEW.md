# Publication and provenance review

## Privacy

The academic submission archives, PDF/DOCX report, student number, raw card records, serial screenshots, original student-ID photographs, QR codes and private computer paths are not included in this public package. Chosen original photographs were visually inspected for ID cards and checked for EXIF data. The finished-product and open-case photographs are AI-assisted privacy edits, labeled as such; original technical photographs preserve assembly evidence. The repository owner's public GitHub username is used for credit.

The personal default LinkedIn URL in the original firmware was replaced with `https://example.com/` and its menu label changed to DEMO URL. URL-only legacy ownership recognition was disabled (a shared URL cannot establish ownership). A previous demo tag that was recognized solely by the old URL may now need a fresh authorized test tag; the rest of the firmware is preserved. The original private firmware archive is unchanged.

Importantly, the local firmware can still store tag UIDs and diagnostic data in NVS and print them to Serial. Do not publish dumps or device flash backups. Source code does not contain recorded tag UIDs or private keys from real cards.

## License and credit review

| Material | Status |
|---|---|
| Bruce firmware | Upstream repository identifies AGPL-3.0. Full license text retained here for reference. |
| Final project sketch | Independent final lab sketch uses Adafruit libraries; Bruce research and prior adaptations were part of development. Exact line-by-line derivation and upstream revisions are not established from the final standalone sketch alone. |
| Adafruit PN532/GFX/ST7735/BusIO and Espressif Arduino core | External dependencies, installed separately. Their license texts and notices remain in their respective source repositories. |
| CAD, schematic, project photos and engineering notes | Project materials. No new license grant is presumed for them. |
| Ben 10 / Upgrade | Conceptual inspiration only; no franchise artwork or logos distributed. |
| Dr. Maker video | Linked as inspiration; no video or copied media included. |

**Before public release:** the repository owner should confirm the firmware's source provenance. Where Bruce code was adapted, keep its copyright notices, original attribution and applicable AGPL-3.0 terms, and provide the corresponding source. AGPL-3.0 is the recommended firmware license if such material is retained. Obtain any needed permissions and approve the license for original contributions before adding a repository-root LICENSE file. This archive deliberately does not grant rights on the owner's behalf. The supplied upstream license is not a declaration that all media/CAD are AGPL-licensed.

Upstream: https://github.com/BruceDevices/firmware

The public sketch was compared against the final user-confirmed firmware: the privacy URL and legacy URL check are the intentional changes. No new hardware run or Arduino compile was performed for the sanitized copy. KiCad export and ZIP integrity are checked during packaging.
