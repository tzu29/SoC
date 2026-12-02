# HW1｜AXI 與 AHB Master／Slave Wrapper 設計

含 DMA 的 UART 作為 SIP。CPU 透過 UART 的 Slave 介面設定傳送參數；DMA 擔任另一個 Master，從 Memory Controller 讀取資料並搬入 UART TX FIFO。

## 一、系統角色

| 元件 | 匯流排角色 | 功能 |
| --- | --- | --- |
| CPU | Master | 設定 UART／DMA，傳送完成後讀取狀態 |
| UART 暫存器介面 | Slave | 接收 CPU 的設定，提供狀態讀取 |
| UART 內部 DMA | Master | 發起 burst read，將資料從記憶體搬入 TX FIFO |
| Memory Controller | Slave | 接收 DMA 讀取要求並回傳資料 |

## 二、AXI Wrapper 有限狀態機

</details>
<details AHB_Master_Read>
  <summary>AHB_Master_Read</summary>

  ![AHB_Master_Read](AHB_Master_Read.png)
  
</details>

</details>
<details  AHB_Master_Write>
  <summary>AHB_Master_Write</summary>

  ![AHB_Master_Write](AHB_Master_Write.png)
  
</details>
<details  AHB_Slave_Read>
  <summary>AHB_Slave_Read</summary>

  ![AHB_Slave_Read](AHB_Slave_Read.png)
  
</details>

</details>
<details  AHB_Slave_Write>
  <summary>AHB_Slave_Write</summary>

  ![AHB_Slave_Write](AHB_Master_Write.png)
  
</details>

</details>
<details  AHB_MSC>
  <summary>AHB_MSC</summary>

  ![AHB_MSC](AHB_MSC.png)
  
</details>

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
<details  AXI_Slave_Read>
  <summary>AXI_Slave_Read</summary>

  ![AXI_Slave_Read](AXI_Slave_Read.png)
  
</details>

</details>
<details  AXI_Slave_Write>
  <summary>AXI_Slave_Write</summary>

  ![AXI_Slave_Write](AXI_Master_Write.png)
  
</details>

</details>
<details  AXI_MSC>
  <summary>AXI_MSC</summary>

  ![AXI_MSC](AXI_MSC.png)
  
</details>
