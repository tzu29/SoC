`timescale 1ns/1ps
module axi_gpio_debounce #(
    parameter integer BTN_WIDTH = 1,
    parameter integer LED_WIDTH = 8,
    parameter integer CLK_HZ = 50000000,
    parameter integer DEBOUNCE_MS = 50,
    parameter integer BTN_ACTIVE_LOW = 0
)(
    input wire s_axi_aclk, input wire s_axi_aresetn,
    input wire [5:0] s_axi_awaddr, input wire [2:0] s_axi_awprot,
    input wire s_axi_awvalid, output wire s_axi_awready,
    input wire [31:0] s_axi_wdata, input wire [3:0] s_axi_wstrb,
    input wire s_axi_wvalid, output wire s_axi_wready,
    output wire [1:0] s_axi_bresp, output reg s_axi_bvalid,
    input wire s_axi_bready,
    input wire [5:0] s_axi_araddr, input wire [2:0] s_axi_arprot,
    input wire s_axi_arvalid, output wire s_axi_arready,
    output reg [31:0] s_axi_rdata, output wire [1:0] s_axi_rresp,
    output reg s_axi_rvalid, input wire s_axi_rready,
    input wire [BTN_WIDTH-1:0] btn,
    output wire [LED_WIDTH-1:0] led,
    (* X_INTERFACE_INFO = "xilinx.com:signal:interrupt:1.0 ip2intc_irpt INTERRUPT",
       X_INTERFACE_PARAMETER = "SENSITIVITY LEVEL_HIGH" *)
    output wire ip2intc_irpt
);
    // Parameter limits: 1 <= BTN_WIDTH, LED_WIDTH <= 32; CLK_HZ >= 1000.
    localparam integer TICKS_RAW = (CLK_HZ / 1000) * DEBOUNCE_MS;
    localparam integer TICKS = TICKS_RAW < 1 ? 1 : TICKS_RAW;
    localparam integer CW = TICKS <= 1 ? 1 : $clog2(TICKS);
    (* ASYNC_REG = "TRUE" *) reg [BTN_WIDTH-1:0] sync1, sync2;
    reg [BTN_WIDTH-1:0] stable, previous;
    reg [CW-1:0] count [0:BTN_WIDTH-1];
    wire [BTN_WIDTH-1:0] normalized = BTN_ACTIVE_LOW ? ~sync2 : sync2;
    wire [BTN_WIDTH-1:0] rising = stable & ~previous;
    reg [31:0] led_reg, irq_enable, irq_pending;
    reg aw_saved, w_saved;
    reg [5:0] awaddr_saved;
    reg [31:0] wdata_saved;
    reg [3:0] wstrb_saved;
    wire [31:0] write_mask = {{8{wstrb_saved[3]}}, {8{wstrb_saved[2]}},
                              {8{wstrb_saved[1]}}, {8{wstrb_saved[0]}}};
    wire commit = aw_saved && w_saved && !s_axi_bvalid;
    wire clear_pending = commit && awaddr_saved[5:2] == 4'h3;
    wire [31:0] events = {{(32-BTN_WIDTH){1'b0}}, rising};
    assign led = led_reg[LED_WIDTH-1:0];
    assign ip2intc_irpt = |(irq_pending & irq_enable);
    assign s_axi_awready = !aw_saved && !s_axi_bvalid;
    assign s_axi_wready = !w_saved && !s_axi_bvalid;
    assign s_axi_arready = !s_axi_rvalid;
    assign s_axi_bresp = 2'b00;
    assign s_axi_rresp = 2'b00;
    integer i;
    always @(posedge s_axi_aclk) begin
        if (!s_axi_aresetn) begin
            // Initialize synchronizers to the physical inactive level.
            sync1 <= {BTN_WIDTH{BTN_ACTIVE_LOW != 0}};
            sync2 <= {BTN_WIDTH{BTN_ACTIVE_LOW != 0}};
            stable <= 0; previous <= 0;
            for (i=0; i<BTN_WIDTH; i=i+1) count[i] <= 0;
        end else begin
            sync1 <= btn; sync2 <= sync1; previous <= stable;
            for (i=0; i<BTN_WIDTH; i=i+1) begin
                if (normalized[i] == stable[i]) count[i] <= 0;
                else if (count[i] == TICKS-1) begin
                    stable[i] <= normalized[i]; count[i] <= 0;
                end else count[i] <= count[i] + 1'b1;
            end
        end
    end
    always @(posedge s_axi_aclk) begin
        if (!s_axi_aresetn) begin
            aw_saved <= 0; w_saved <= 0; awaddr_saved <= 0;
            wdata_saved <= 0; wstrb_saved <= 0;
            s_axi_bvalid <= 0; s_axi_rvalid <= 0; s_axi_rdata <= 0;
            led_reg <= 0; irq_enable <= 0; irq_pending <= 0;
        end else begin
            // A new event wins over software clearing the same pending bit.
            irq_pending <= (irq_pending & ~(clear_pending ?
                            (wdata_saved & write_mask) : 32'b0)) | events;
            if (s_axi_awready && s_axi_awvalid) begin
                aw_saved <= 1; awaddr_saved <= s_axi_awaddr;
            end
            if (s_axi_wready && s_axi_wvalid) begin
                w_saved <= 1; wdata_saved <= s_axi_wdata;
                wstrb_saved <= s_axi_wstrb;
            end
            if (s_axi_bvalid && s_axi_bready) s_axi_bvalid <= 0;
            if (commit) begin
                aw_saved <= 0; w_saved <= 0; s_axi_bvalid <= 1;
                case (awaddr_saved[5:2])
                    4'h0: led_reg <= (led_reg & ~write_mask) |
                                     (wdata_saved & write_mask);
                    4'h2: irq_enable <= (irq_enable & ~write_mask) |
                                        (wdata_saved & write_mask);
                    default: begin end
                endcase
            end
            if (s_axi_rvalid && s_axi_rready) s_axi_rvalid <= 0;
            if (s_axi_arvalid && s_axi_arready) begin
                s_axi_rvalid <= 1;
                case (s_axi_araddr[5:2])
                    4'h0: s_axi_rdata <= led_reg;
                    4'h1: s_axi_rdata <= {{(32-BTN_WIDTH){1'b0}}, stable};
                    4'h2: s_axi_rdata <= irq_enable;
                    4'h3: s_axi_rdata <= irq_pending;
                    default: s_axi_rdata <= 0;
                endcase
            end
        end
    end
endmodule


