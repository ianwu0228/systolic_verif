`timescale 1ns/1ps
module tb_postapr_stream;
import matrix_mult_pkg::*;
logic clk_i = 0;
parameter real CLOCK_PERIOD=5.0;
always #(CLOCK_PERIOD/2) clk_i = ~clk_i;
logic rstn_async_i = 0;
logic ext_en_i = 1;
logic start_i = 0;
logic en_i = 1;
test_config_struct test_config;
data_config_struct data_config;
external_inputs_struct ext_inputs;
extra_output_bits_struct extra_output_bits;
wire [63:0] ext_result;
wire ext_valid;
wire ib_cenb, wb_cenb, ob_read_cenb, ob_write_cenb;
integer weight_matrix [0:3][0:3];
logic [31:0] expected_rows [0:511];
logic [31:0] expected_row;
logic [63:0] expected_signature;
integer inputs_seen = 0;
integer outputs_seen = 0;
integer tests = 0;
logic check_signature = 0;
logic check_sa_register = 0;
logic expected_sa_valid = 0;
integer registered_outputs_seen = 0;
integer product_sum;
integer run_seed=8804, seed_discard;
logic [63:0] model_pattern;
logic model_valid=0, model_stopped=0;
logic [6:0] model_latency='0;
wire reference_valid=test_config.bypass[0] ? ext_inputs.ext_valid : model_valid;
wire [31:0] reference_input=test_config.bypass[0] ? ext_inputs.ext_input : model_pattern[63:32];
covergroup stream_cg with function sample(bit bist,bit relu_on,bit bubbles,int count);
 cp_bist: coverpoint bist;
 cp_relu: coverpoint relu_on;
 cp_bubbles: coverpoint bubbles;
 cp_count: coverpoint count { bins empty={0}; bins single={1}; bins short_stream={[2:31]}; bins long_stream={[32:256]}; }
 features: cross cp_bist,cp_relu,cp_bubbles;
endgroup
stream_cg stream_cov=new;
// Model only externally supplied seed, controls and stop code; never feed DUT
// generator state into the expected arithmetic or expected signature.
always @(posedge clk_i) begin
 if (!dut.rstn_i) begin
   model_pattern={ext_inputs.ext_input,ext_inputs.ext_psum};
   model_valid=0; model_stopped=0; model_latency='0;
 end else if (en_i) begin
   if (!test_config.bypass[0]) begin
      if (dut.driver_valid_o_w !== model_valid)
         $fatal(1,"Independent driver valid mismatch");
      if (model_valid && dut.driver_data_w !== model_pattern)
         $fatal(1,"Independent LFSR/register pattern mismatch");
   end
   if (dut.ext_valid_o_w !== model_latency[6])
      $fatal(1,"Core external latency/bubble mismatch");
   model_latency <= {model_latency[5:0],reference_valid};
   if (test_config.mode[0]) begin
      model_valid <= test_config.driver_valid;
      if (test_config.driver_valid) model_pattern <= {ext_inputs.ext_input,ext_inputs.ext_psum};
   end else begin
      model_valid <= test_config.driver_valid && !model_stopped && model_pattern != test_config.driver_stop_code;
      if (model_pattern == test_config.driver_stop_code) model_stopped <= 1;
      else if (test_config.driver_valid && !model_stopped) model_pattern <= next_pattern(model_pattern);
   end
 end
end
task automatic stim_tick; @(posedge clk_i); #1; endtask
initial begin #10000000; $fatal(1,"Wrapper stream watchdog"); end

integer relu_enable = 0;
integer zero_tile_enable = 0;

matrix_mult_wrapper_3 dut (
    .VDD(1'b1), .VSS(1'b0), .clk_i(clk_i), .rstn_async_i(rstn_async_i), .en_i(en_i),
    .start_i(start_i), .test_config_i(test_config), .data_config_i(data_config),
    .ext_en_i(ext_en_i), .ext_inputs_i(ext_inputs),
    .ext_result_o(ext_result), .ext_valid_o(ext_valid),
    .extra_output_bits_o(extra_output_bits),
    .ib_mem_cenb_o(ib_cenb), .wb_mem_cenb_o(wb_cenb),
    .ob_mem_cenb_R_o(ob_read_cenb), .ob_mem_cenb_W_o(ob_write_cenb),
    .ib_mem_data_i(32'b0), .wb_mem_data_i(32'b0),
    .ob_mem_data_R_i(64'b0), .ob_mem_data_W_i(64'b0)
);

function automatic [63:0] next_pattern(input [63:0] state);
    next_pattern = {state[62:0], state[63] ^ state[62] ^ state[61] ^ state[52]};
endfunction

function automatic [63:0] next_signature(input [63:0] state);
    next_signature = {state[62:0], state[62] ^ state[61] ^ state[60] ^ state[51]};
endfunction

always @(posedge clk_i) begin
    if (dut.rstn_i && ext_en_i) begin
        if (!ib_cenb || !wb_cenb || !ob_read_cenb || !ob_write_cenb)
            $fatal(1, "External/BIST accessed a memory");
        if (reference_valid) begin
            for (integer col = 0; col < 4; col++) begin
                product_sum = 0;
                for (integer k = 0; k < 4; k++)
                    product_sum = product_sum + $signed(reference_input[k*8+:8])*weight_matrix[k][col];
                if (product_sum < -128) product_sum = -128;
                if (relu_enable && product_sum < 0) product_sum = 0;
                if (product_sum > 127) product_sum = 127;
                expected_rows[inputs_seen][col*8+:8] = product_sum;
            end
            inputs_seen++;
        end
        if (dut.ext_valid_o_w) begin
            if (outputs_seen >= inputs_seen)
                $fatal(1, "Unexpected output valid");
            expected_row = expected_rows[outputs_seen];
            if (dut.ext_result_w !== expected_row)
                $fatal(1, "Output %0d: got=%h expected=%h", outputs_seen, dut.ext_result_w, expected_row);
            if (check_signature) begin
                // TA-approved early stop: use independent LFSR model, not DUT signature.
                if (!model_stopped && model_pattern != test_config.driver_stop_code)
                    expected_signature = next_signature(expected_signature) ^ {32'b0, expected_row};
            end else if (!check_sa_register &&
                         (!ext_valid || ext_result !== {32'b0, expected_row}))
                $fatal(1, "External wrapper output mismatch");
            outputs_seen++;
        end
        if (check_sa_register) begin
            if (ext_valid !== expected_sa_valid)
                $fatal(1, "Analyzer register valid latency mismatch");
            if (ext_valid) begin
                if (registered_outputs_seen >= outputs_seen ||
                    ext_result !== {32'b0, expected_rows[registered_outputs_seen]})
                    $fatal(1, "Analyzer register data mismatch");
                registered_outputs_seen++;
            end
        end
        expected_sa_valid <= dut.ext_valid_o_w;
    end else begin
        expected_sa_valid <= 1'b0;
    end
end

task automatic prepare(input logic bist_test, input integer pattern_count);
    logic [63:0] seed, stop_code;
    begin
        rstn_async_i = 0;
        test_config = '0;
        data_config = '0;
        data_config.extra_config_i[0] = relu_enable[0];
        data_config.extra_config_i[1] = zero_tile_enable[0];
        ext_inputs = '0;
        inputs_seen = 0;
        outputs_seen = 0;
        check_signature = bist_test;
        check_sa_register = 0;
        registered_outputs_seen = 0;
        seed = 64'h123456789abcdef0 ^ tests;
        stop_code = seed;
        for (integer i = 0; i < pattern_count; i++)
            stop_code = next_pattern(stop_code);
        test_config.bypass = bist_test ? 3'b000 : 3'b101;
        test_config.mode = 2'b00;
        test_config.driver_stop_code = stop_code;
        ext_inputs.ext_input = seed[63:32];
        ext_inputs.ext_psum = seed[31:0];
        expected_signature = {seed[31:0], seed[63:32]};
        repeat (3) stim_tick();
        rstn_async_i = 1;
        repeat (5) stim_tick();
        if (extra_output_bits.extra_config_o !== {7'b0, relu_enable[0]})
            $fatal(1, "ReLU scan readback mismatch");
        // Send four unskewed weight rows with a four-clock load window.
        ext_inputs.ext_weight_en = 1;
        for (integer row = 0; row < 4; row++) begin
            for (integer col = 0; col < 4; col++) begin
                weight_matrix[row][col] = $urandom_range(0, 14) - 7;
                ext_inputs.ext_weight[col] = weight_matrix[row][col];
            end
            stim_tick();
        end
        ext_inputs.ext_weight_en = 0;
        repeat (5) stim_tick();
    end
endtask

task automatic external_case(input integer row_count, input logic insert_bubbles);
    begin
        prepare(0, 4);
        stream_cov.sample(0,relu_enable[0],insert_bubbles,row_count);
        for (integer row = 0; row < row_count; row++) begin
            ext_inputs.ext_valid = 1;
            for (integer k = 0; k < 4; k++)
                ext_inputs.ext_input[k] = $urandom_range(0, 255);
            stim_tick();
            if (insert_bubbles && row % 3 == 1) begin
                ext_inputs.ext_valid = 0;
                repeat (2) stim_tick();
            end
        end
        ext_inputs.ext_valid = 0;
        repeat (12) stim_tick();
        if (inputs_seen != row_count || outputs_seen != row_count)
            $fatal(1, "External input/output count mismatch");
        tests++;
        $display("PASS: external rows=%0d bubbles=%0d", row_count, insert_bubbles);
    end
endtask

task automatic registered_case(input logic register_driver);
    begin
        prepare(0, 4);
        check_sa_register = 1;
        test_config.bypass = register_driver ? 3'b000 : 3'b001;
        test_config.mode = {1'b1, register_driver};
        for (integer row = 0; row < 9; row++) begin
            ext_inputs.ext_valid = !register_driver;
            test_config.driver_valid = register_driver;
            for (integer k = 0; k < 4; k++)
                ext_inputs.ext_input[k] = $urandom_range(0, 255);
            stim_tick();
            if (row % 3 == 1) begin
                ext_inputs.ext_valid = 0;
                test_config.driver_valid = 0;
                repeat (2) stim_tick();
            end
        end
        ext_inputs.ext_valid = 0;
        test_config.driver_valid = 0;
        repeat (14) stim_tick();
        if (inputs_seen != 9 || outputs_seen != 9 || registered_outputs_seen != 9)
            $fatal(1, "Registered input/output count mismatch");
        if (ext_valid)
            $fatal(1, "Analyzer register valid remained high after the stream");
        tests++;
        $display("PASS: registered analyzer driver_register=%0d", register_driver);
    end
endtask





task automatic bist_case(input integer row_count, input logic insert_bubbles);
    integer clocks;
    begin
        prepare(1, row_count);
        stream_cov.sample(1,relu_enable[0],insert_bubbles,row_count);
        clocks = 0;
        test_config.driver_valid = 1;
        while (!dut.driver_done_w) begin
            stim_tick();
            clocks++;
            test_config.driver_valid = !insert_bubbles || clocks % 7 != 2;
        end
        test_config.driver_valid = 0;
        wait (ext_valid);
        // Completion intentionally precedes pipeline drain. Continue checking arithmetic
        // while the expected signature remains frozen at the stop-code boundary.
        repeat (14) stim_tick();
        if (inputs_seen != row_count || outputs_seen != row_count)
            $fatal(1, "BIST count mismatch: in=%0d out=%0d expected=%0d", inputs_seen, outputs_seen, row_count);
        if (ext_result !== expected_signature)
            $fatal(1, "Signature got=%h expected=%h", ext_result, expected_signature);

        repeat (3) begin
            stim_tick();
            if (!ext_valid || ext_result !== expected_signature)
                $fatal(1, "MISR signature and valid did not remain stable");
        end
        tests++;
        $display("PASS: BIST rows=%0d bubbles=%0d signature=%h", row_count, insert_bubbles, ext_result);
        repeat (2) stim_tick();
    end
endtask

initial begin : TEST_CASE
    string run_mode;
    `ifdef FSDB
    string fsdb_file;
    `endif

    if (!$value$plusargs("ZERO_TILE=%d", zero_tile_enable))
        zero_tile_enable = 0;
    if (zero_tile_enable != 0 && zero_tile_enable != 1)
        $fatal(1, "ZERO_TILE must be 0 or 1");
    if (!$value$plusargs("RELU=%d", relu_enable))
        relu_enable = 0;
    if (relu_enable != 0 && relu_enable != 1)
        $fatal(1, "RELU must be 0 or 1");

    if (!$value$plusargs("MODE=%s", run_mode))
        run_mode = "all";
    if (run_mode != "all" && run_mode != "external" && run_mode != "bist")
        $fatal(1, "MODE must be all, external, or bist");

    `ifdef FSDB
    if (!$value$plusargs("FSDB=%s", fsdb_file))
        fsdb_file = "external_bist.fsdb";
    $fsdbDumpfile(fsdb_file);
    $fsdbDumpvars(0, tb_postapr_stream, "+mda");
    `endif

    void'($value$plusargs("SEED=%d",run_seed));
    seed_discard=$urandom(run_seed);
    test_config = '0; data_config = '0; ext_inputs = '0;
    if (run_mode == "all" || run_mode == "external") begin
        external_case(1, 0);
        external_case(4, 0);
        external_case(32, 0);
        external_case(20, 1);
        registered_case(0);
        registered_case(1);






        for (int t=0;t<4;t++) external_case($urandom_range(2,64),1);
    end
    if (run_mode == "all" || run_mode == "bist") begin
        bist_case(0, 0);
        bist_case(1, 0);
        bist_case(4, 0);
        bist_case(32, 0);
        bist_case(25, 1);
        bist_case(128, 1);
        for (int t=0;t<4;t++) bist_case($urandom_range(2,128),1);
    end
    if (run_mode == "all")
        $display("PASS: all %0d external/BIST cases", tests);
    else
        $display("PASS: all %0d %s cases", tests, run_mode);
    $finish;
end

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

endmodule
