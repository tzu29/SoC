# HW2：Zynq-7020 中斷與 LED 驅動
## 1. 查 Zynq-7020 SoC 技術手冊 UG585-Zynq-7000-Technical Reference Manual
<details>
  <summary>IRQ number</summary>
  
  ![IRQ number](images/IRQ.png)
  ![IRQ number](images/IRQ2.png)
  
</details>
<details pending register>
  <summary>pending register</summary>

  ![pending register](images/interrupt.png)
  ![pending register](images/interrupt%20address.png)
  
</details>
<details>
  <summary>mask register</summary>
  
  ![mask](images/mask.png)
  ![mask](images/mask1.png)  
</details>

## 2. 實作
- AXI GPIO:Block Design
  ![BD](images/BD.png)

- 功能:LED0-7 呈現跑馬燈，按下S6按鈕後，回到 LED0 開始呈跑馬燈狀態
- DEMO影片:
https://youtube.com/shorts/Ip44bSBz-KY?si=1r2elz64bko2AGYh
- IP:Block Design
  ![IPBD](images/IPBD.png)

## 遇到的困難
**問題現象**  
程式下載到 Zynq-7020 開發板後，LED 沒有依照程式設定亮起。當時 SDK 的記憶體配置檔 `lscript.ld` 將這四個程式區段的記憶體配置 `.text`、`.init`、`.fini` 和 `.rodata` 配置在外部記憶體 `ps7_ddr_0`。

**解決方式**  
在 SDK 中將上述四個區段改為晶片內部記憶體 OCM `ps7_ram_0`，重新建置專案並下載程式後，LED 即可正常亮起。

**原因分析**  
`.text` 包含 `main()` 和寫入 AXI GPIO 的指令。原本 CPU 需要從外部 DDR 讀取這些指令，改用 OCM 後，CPU 可以直接從晶片內部記憶體取得指令，執行 GPIO 寫入並點亮 LED。
