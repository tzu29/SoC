# HW3｜透過 SD 卡啟動 Linux

## 基本要求 
1. KERNEL image  
2. FS

## SD 卡開機實作結果

### 1. 從 SD 卡讀取開機映像

![從 SD 卡讀取 uImage 和 devicetree.dtb](images/開機映像.png)

畫面顯示 `Copying Linux from SD to RAM...`，接著讀取核心映像 `uImage` 和裝置樹 `devicetree.dtb`。雖然開機程式未讀到 `uEnv.txt`，後續仍成功載入映像。

### 2. 載入核心、Ramdisk 與裝置樹

![載入核心、Ramdisk 與裝置樹](images/kernel成功載入.png)

三項載入結果都顯示 `OK`。最後一行 `Starting kernel ...` 表示開機程式將控制權交給 Linux 核心。Ramdisk 成功載入是這一步的結果，實際根檔案系統的掛載來源可在進入命令列後查詢。

### 3. 進入命令列並確認 Linux 版本

![PuTTY 中的 uname 查詢結果](images/putty_open.png)

在 PuTTY 的 `zynq>` 提示字元輸入 `uname -a`，可看到核心版本為 `4.19.0-xilinx-54851-g9c71c6e-dirty`。接著執行 `uname -m`，系統回傳 `armv7l`。這兩項輸出確認板上的 Linux 已能接受並執行指令。

## Linux 檔案系統與掛載指令

掛載是把檔案系統接到 Linux 目錄樹中的某個位置。例如把 SD 卡分割區掛載到 `/mnt/sd` 後，就能在該目錄查看卡上的檔案。以下指令可在開機後的 `zynq>` 輸入。

### 查詢根檔案系統與 SD 卡

```sh
cat /proc/mounts
awk '$2 == "/" {print $1, $2, $3}' /proc/mounts
cat /proc/partitions
ls /dev/mmcblk*
```

| 指令 | 用途 |
| --- | --- |
| `cat /proc/mounts` | 查看已掛載的檔案系統。前 3 欄依序為來源、掛載點與檔案系統類型。 |
| `awk '$2 == "/" {print $1, $2, $3}' /proc/mounts` | 只列出掛載點為根目錄 `/` 的紀錄，可作為作業中 FS 的補充驗證。 |
| `cat /proc/partitions` | 查看核心辨識到的儲存裝置與分割區。 |
| `ls /dev/mmcblk*` | 查看實際裝置名稱，例如 `mmcblk0` 代表整張卡，`mmcblk0p1` 代表第一個分割區。 |

### 手動掛載 SD 卡並查看檔案

以下以 `/dev/mmcblk0p1` 為例，請依板上查到的分割區名稱代入。先檢查它是否已掛載。

```sh
awk '$1 == "/dev/mmcblk0p1" {print $2}' /proc/mounts
```

若有輸出，可直接用 `ls` 查看該掛載目錄。若確認這是要查看的分割區且尚未掛載，用以下指令以唯讀方式掛載。執行掛載需要相應權限。

```sh
mkdir -p /mnt/sd
mount -o ro /dev/mmcblk0p1 /mnt/sd
```

掛載成功後，確認掛載紀錄並列出檔案。

```sh
awk '$2 == "/mnt/sd" {print $1, $2, $3}' /proc/mounts
ls -l /mnt/sd
```

查看完畢後，卸載本次手動掛載的分割區。

```sh
cd /
umount /mnt/sd
```

## 補充觀察

![啟動程序完成與 USB 訊息](images/完成啟動程序並進入命令列.png)

序列埠顯示 `rcS Complete`，接著出現 `zynq>`。同一畫面出現 USB 裝置描述符讀取錯誤 `error -110`。本次以命令列成功執行 `uname` 作為 Linux 開機完成的驗證。
