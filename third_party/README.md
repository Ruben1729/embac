# Vendored dependencies

These unmodified source snapshots provide CMSIS core definitions and the register maps for the selected devices. No STM32Cube HAL implementations are linked.

| Directory | Upstream | License |
| --- | --- | --- |
| `cmsis-core` | [ARM CMSIS 5](https://github.com/ARM-software/CMSIS_5) | Included Apache-2.0 license |
| `cmsis-device-g4` | [ST CMSIS device G4](https://github.com/STMicroelectronics/cmsis-device-g4) | Included Apache-2.0 license |
| `cmsis-device-wb` | [ST CMSIS device WB](https://github.com/STMicroelectronics/cmsis-device-wb) | Included Apache-2.0 license |
| `nrfx-mdk` | [Nordic Semiconductor nrfx MDK](https://github.com/NordicSemiconductor/nrfx/tree/master/mdk) | Included BSD-3-Clause license |
| `stm32-wpan` | [STM32CubeWB v1.22.0](https://github.com/STMicroelectronics/STM32CubeWB/tree/v1.22.0/Middlewares/ST/STM32_WPAN) | Included ST SLA0044; command serializers, mailbox ABI reference headers, and signed WB3x CPU2 binary |

[manifest.json](manifest.json) records the source URLs and SHA-256 of every vendored file. Upstream URLs identify the retrieval location; the committed file contents and hashes pin this snapshot. Updating a snapshot requires reviewing the source/license changes and regenerating those hashes. Builds use these local files without fetching upstream.

The optional WPAN subset has its own [manifest](stm32-wpan/manifest.json) and [license](stm32-wpan/LICENSE.txt). Only its four BLE command-serialization C files are compiled. The IPCC transport, clock/peripheral code, and public Bluetooth API are implemented in embac. The proprietary CPU2 binary runs only on ST hardware and is installed separately through FUS; no ST Cube HAL source is linked. [Release notes](stm32-wpan/wireless/Release_Notes.html) pin the binary/FUS compatibility and memory rules. Unused WPAN features and an RTOS are not vendored as application dependencies.
