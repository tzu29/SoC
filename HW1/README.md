# HW1｜AXI 與 AHB Master／Slave Wrapper 設計

本作業選用內含 DMA 的 UART 作為 SIP。CPU 透過 UART 的 Slave 介面設定傳送參數；DMA 擔任另一個 Master，從 Memory Controller 讀取資料並搬入 UART TX FIFO。以下分別以 AXI 與 AHB 描述此系統。

## 一、系統角色

| 元件 | 匯流排角色 | 功能 |
| --- | --- | --- |
| CPU | Master | 設定 UART／DMA，傳送完成後讀取狀態 |
| UART 暫存器介面 | Slave | 接收 CPU 的設定，提供狀態讀取 |
| UART 內部 DMA | Master | 發起 burst read，將資料從記憶體搬入 TX FIFO |
| Memory Controller | Slave | 接收 DMA 讀取要求並回傳資料 |

## 二、AXI Wrapper 有限狀態機

</details>
<details AXI_Master_Read>
  <summary>AXI_Master_Read</summary>

  ![AXI_Master_Read](AXI_Master_Read.png)
  
</details>

</details>
<details  AXI_Master_Write>
  <summary>AXI_Master_Write</summary>

  ![AXI_Master_Write](AXI_Master_Write.png)
  
</details>
<details  AXI_Master_Write>
  <summary>AXI_Master_Write</summary>

  ![AXI_Master_Write](AXI_Master_Write.png)
  
</details>

## 四、Message Sequence Chart

兩圖使用相同的傳送情境。先看 CPU 如何設定 UART，再追蹤 DMA 取得資料的路徑，最後確認 UART 如何通知 CPU 傳送完成。

### 圖 7　AXI：DMA 四拍讀取與 UART 傳送
![AXI Message Sequence Chart](./images/AXI_MSC.png)

### 圖 8　AHB：匯流排仲裁、INCR4 與等待週期
![AHB Message Sequence Chart](./images/AHB_MSC.png)

## 五、遇到的困難與修正

| 繪圖時遇到的問題 | 修正方式 |
| --- | --- |
| UART SIP 同時有 Master 與 Slave，容易把兩個角色畫在同一條生命線 | 將 UART 暫存器介面與內部 DMA 分開。CPU 存取的是 UART Slave；向記憶體發出讀取的是 DMA Master。 |
| 原本的 AXI 寫入圖把 AW 與 W 畫成前後相依，容易誤解握手順序 | 在同一個狀態中分別追蹤 AW 與 W 的握手；收齊位址與最後一拍資料後，再進入寫入回應階段。 |
| 狀態轉移條件較長，文字與回返箭頭重疊 | 將條件移到狀態框右側，箭頭只呈現方向；時序圖則在箭頭上方標示動作。 |
