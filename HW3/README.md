# HW3｜Zynq-7000 從 SD 卡啟動 Linux

本作業透過 UART 終端機記錄 Zynq-7000 的重新開機過程。U-Boot 從 SD 卡讀取 Linux 核心、裝置樹與 RAM disk，接著啟動核心，最後出現可輸入指令的 `zynq>` 提示字元。

## 一、SD 卡載入的檔案

| 檔案 | 用途 | UART 實際讀取量 |
| --- | --- | ---: |
| `uImage` | Linux 核心映像 | 4,154,824 bytes |
| `devicetree.dtb` | 描述板上的硬體與周邊配置，供核心辨識裝置 | 10,069 bytes |
| `uramdisk.image.gz` | 壓縮的 RAM disk，提供此次開機使用的根檔案系統 | 5,310,018 bytes |

## 二、操作步驟

1. 將準備好的開機 SD 卡插入開發板，依板卡設定選擇 SD 開機模式。
2. 使用 UART 連接電腦與開發板，在 PuTTY 開啟對應的序列埠。
3. 開啟開發板電源；若已在 `zynq>` 提示字元，可輸入 `reboot` 重新觀察啟動流程。
4. 保留從 U-Boot 讀取映像到 Linux 出現提示字元的輸出，依下表核對各階段。

## 三、預期結果與實際紀錄

| 驗證項目 | 預期結果 | UART 實際觀察 | 判定 |
| --- | --- | --- | --- |
| 映像來源 | U-Boot 從 SD 載入映像 | `Copying Linux from SD to RAM...`，後續三個檔案皆回報讀取量 | 通過 |
| 核心啟動 | 控制權交給 Linux kernel | `Starting kernel ...`，接著印出 Linux 版本 | 通過 |
| 根檔案系統 | 核心成功掛載 rootfs | `VFS: Mounted root (ext4 filesystem) on device 1:0.` | 通過 |
| 使用者環境 | 啟動腳本執行到結尾，出現 shell | `rcS Complete`，接著出現 `zynq>` | 通過 |
| 額外掛載 SD 分割區 | `/dev/mmcblk0p1` 掛載至 `/mnt` | 啟動腳本回報 `No such file or directory` | 此次掛載失敗 |

## 四、UART 開機紀錄節錄

以下依原始輸出順序摘錄，省略中間的裝置初始化訊息。

    zynq> reboot
    Copying Linux from SD to RAM...
    reading uImage
    4154824 bytes read in 2405 ms (1.6 MiB/s)
    reading devicetree.dtb
    10069 bytes read in 54 ms (181.6 KiB/s)
    reading uramdisk.image.gz
    5310018 bytes read in 2248 ms (2.3 MiB/s)
    Starting kernel ...
    VFS: Mounted root (ext4 filesystem) on device 1:0.
    rcS Complete
    zynq>

## 五、遇到的困難與判讀

### 1. U-Boot 顯示找不到 `uEnv.txt`

第一次看到 `Unable to read file uEnv.txt`，很難單靠這一行判斷是否開機失敗。繼續往下讀，U-Boot 隨後成功讀取 `uImage`、`devicetree.dtb` 與 `uramdisk.image.gz`，並印出 `Starting kernel ...`。這些後續訊息確認此次開機流程有繼續執行。

### 2. 已經看到 `zynq>`，前面卻有掛載錯誤

紀錄中有兩次不同目的的存取。第一次是 U-Boot 從 SD 卡讀取開機映像，三個檔案都有成功讀取的紀錄。第二次是 Linux 啟動腳本嘗試把 SD 分割區掛到 `/mnt`，這一步回報失敗。此次 Linux 使用 RAM disk 作為根檔案系統，因此仍能完成啟動並進入 shell。
