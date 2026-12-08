`timescale 1ns/1ps
module tb_postapr_memory;
    import matrix_mult_pkg::*;

    parameter real CLOCK_PERIOD = 5.0;

    logic clk_i = 0;
    always #(CLOCK_PERIOD / 2.0) clk_i = ~clk_i;

    logic rstn_async_i = 0;
    logic en_i        = 1;
    logic start_i     = 0;
    logic ext_en_i    = 0;

    test_config_struct       test_config = '0;
    data_config_struct       data_config = '0;
    external_inputs_struct   ext_inputs  = '0;
    extra_output_bits_struct extra_output_bits;

    wire [63:0] ext_result;
    wire ext_valid, done;
    wire ib_cenb, ib_wenb, wb_cenb, wb_wenb;
    wire [9:0] ib_addr, wb_addr, ob_read_addr, ob_write_addr;
    wire [31:0] ib_data, wb_data;
    wire ob_read_cenb, ob_read_wenb, ob_write_cenb, ob_write_wenb;
    wire [63:0] ob_read_data, ob_read_unused, ob_write_data, ob_write_unused;

    logic [63:0] expected_result [0:1023];
    string data_dir;

    // Compile the synthesized wrapper netlist, not the RTL wrapper.
    matrix_mult_wrapper_3 dut (
        .VDD(1'b1), .VSS(1'b0),
        .clk_i                (clk_i),
        .rstn_async_i         (rstn_async_i),
        .en_i                 (en_i),
        .start_i              (start_i),
        .ext_en_i             (ext_en_i),
        .test_config_i        (test_config),
        .data_config_i        (data_config),
        .ext_inputs_i         (ext_inputs),
        .ext_result_o         (ext_result),
        .ext_valid_o          (ext_valid),
        .done_o               (done),
        .extra_output_bits_o  (extra_output_bits),
        .ib_mem_cenb_o        (ib_cenb),
        .ib_mem_wenb_o        (ib_wenb),
        .ib_mem_addr_o        (ib_addr),
        .ib_mem_data_i        (ib_data),
        .wb_mem_cenb_o        (wb_cenb),
        .wb_mem_wenb_o        (wb_wenb),
        .wb_mem_addr_o        (wb_addr),
        .wb_mem_data_i        (wb_data),
        .ob_mem_cenb_R_o      (ob_read_cenb),
        .ob_mem_wenb_R_o      (ob_read_wenb),
        .ob_mem_addr_R_o      (ob_read_addr),
        .ob_mem_data_R_i      (ob_read_data),
        .ob_mem_data_R_o      (ob_read_unused),
        .ob_mem_cenb_W_o      (ob_write_cenb),
        .ob_mem_wenb_W_o      (ob_write_wenb),
        .ob_mem_addr_W_o      (ob_write_addr),
        .ob_mem_data_W_o      (ob_write_data),
        .ob_mem_data_W_i      (ob_write_unused)
    );

    // The SRAM models remain outside the synthesized wrapper.
    mem_emulator_3 #(.WIDTH(32), .SIZE(1024)) ib_mem (
        .clk_i(clk_i), .cenb_i(ib_cenb), .wenb_i(ib_wenb),
        .addr_i(ib_addr), .d_i(32'b0), .q_o(ib_data)
    );

    mem_emulator_3 #(.WIDTH(32), .SIZE(1024)) wb_mem (
        .clk_i(clk_i), .cenb_i(wb_cenb), .wenb_i(wb_wenb),
        .addr_i(wb_addr), .d_i(32'b0), .q_o(wb_data)
    );

    mem2p_emulator_3 #(.WIDTH(64), .SIZE(1024)) ob_mem (
        .clk_i(clk_i),
        .cenb_a_i(ob_read_cenb), .wenb_a_i(ob_read_wenb),
        .addr_a_i(ob_read_addr), .d_a_i(ob_read_unused), .q_a_o(ob_read_data),
        .cenb_b_i(ob_write_cenb), .wenb_b_i(ob_write_wenb),
        .addr_b_i(ob_write_addr), .d_b_i(ob_write_data), .q_b_o(ob_write_unused)
    );


initial begin : annotation
 string sdf, corner, wave;
 `ifdef SDF_MAX
 $sdf_annotate("design.sdf",dut,,"sdf_annotation.log","MAXIMUM");
 `elsif SDF_MIN
 $sdf_annotate("design.sdf",dut,,"sdf_annotation.log","MINIMUM");
 `endif
 if ($value$plusargs("VCD=%s",wave)) begin
  $dumpfile(wave); $dumpvars(1); $dumpvars(1,dut);
 end
end

 integer m=4,n=4,k=4,io=0,wo=0,oo=0,relu=0,skip=0,cycles=0,writes=0,checks=0;
 localparam [63:0] GUARD=64'hdead_beef_cafe_1234;
 initial begin #10000000; $fatal(1,"WATCHDOG"); end
 always @(posedge clk_i) if(rstn_async_i && !ob_write_cenb && !ob_write_wenb) begin
   if ($isunknown({ob_write_addr,ob_write_data})) $fatal(1,"Unknown output write");
   if (ob_write_addr<oo || ob_write_addr>=oo+m*n/4) $fatal(1,"Out of range write");
   writes++;
 end
 initial begin
  if (!$value$plusargs("CASE_DIR=%s",data_dir)) $fatal(1,"CASE_DIR required");
  void'($value$plusargs("M=%d",m)); void'($value$plusargs("N=%d",n)); void'($value$plusargs("K=%d",k));
  void'($value$plusargs("I_OFFSET=%d",io)); void'($value$plusargs("W_OFFSET=%d",wo)); void'($value$plusargs("O_OFFSET=%d",oo));
  void'($value$plusargs("RELU=%d",relu)); void'($value$plusargs("ZERO_TILE=%d",skip));
  $readmemh({data_dir,"/ACT_MEM.hex"},ib_mem.data);
  $readmemh({data_dir,"/WEIGHT_MEM.hex"},wb_mem.data);
  $readmemh({data_dir,"/OUTPUT_MEM.hex"},expected_result);
  for(int a=0;a<1024;a++) ob_mem.data[a]=GUARD;
  test_config.bypass=3'b101;
  data_config.i_rows=m; data_config.w_rows=k; data_config.w_cols=n;
  data_config.i_offset=io; data_config.w_offset=wo; data_config.psum_offset=oo;
  data_config.extra_config_i[0]=relu; data_config.extra_config_i[1]=skip;
  repeat(3) @(negedge clk_i); rstn_async_i=1;
  repeat(5) @(negedge clk_i); start_i=1;
  @(negedge clk_i); start_i=0;
  while(done!==1'b1 && cycles<20000) begin @(negedge clk_i); cycles++; end
  if(done!==1'b1) $fatal(1,"Completion timeout");
  repeat(2) @(negedge clk_i);
  for(int a=0;a<1024;a++) begin
   if(a>=oo && a<oo+m*n/4) begin
    if($isunknown(expected_result[a]) || ob_mem.data[a]!==expected_result[a])
      $fatal(1,"Mismatch addr=%0d actual=%h expected=%h",a,ob_mem.data[a],expected_result[a]);
    checks++;
   end else if(ob_mem.data[a]!==GUARD) $fatal(1,"Guard modified addr=%0d",a);
  end
  $writememh("actual_output.hex",ob_mem.data);
  $display("PASS: post-APR memory M=%0d N=%0d K=%0d relu=%0d skip=%0d words=%0d cycles=%0d writes=%0d",m,n,k,relu,skip,checks,cycles,writes);
  $finish;
 end
endmodule
