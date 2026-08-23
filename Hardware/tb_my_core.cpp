#include <iostream>
#include <hls_stream.h>
#include <ap_int.h>
#include <ap_axi_sdata.h>

#define INPUT_WIDTH            12
#define COEFF_WIDTH            13
#define OUTPUT_WIDTH           12
#define DCT_SHIFT              12

#define QUANT_RECIP_WIDTH       9
#define QUANT_OUTPUT_WIDTH      8
#define QUANT_SHIFT            12

#define BLOCKS_PER_GROUP        6
#define LUMA_BLOCKS             4
#define BLOCK_SIZE              8

typedef ap_axiu<64, 0, 0, 0> axis64_t;


/*
 * Declaration of the HLS top function implemented in my_core.cpp.
 */
void my_core(
    hls::stream<axis64_t> &s_axis,
    hls::stream<axis64_t> &m_axis
);


/* ============================================================
 * Golden-model constants
 * ============================================================ */

static const int TB_DCT_COEFF[8][8] = {
    { 1448,  1448,  1448,  1448,  1448,  1448,  1448,  1448},
    { 2009,  1703,  1138,   400,  -400, -1138, -1703, -2009},
    { 1892,   784,  -784, -1892, -1892,  -784,   784,  1892},
    { 1703,  -400, -2009, -1138,  1138,  2009,   400, -1703},
    { 1448, -1448, -1448,  1448,  1448, -1448, -1448,  1448},
    { 1138, -2009,   400,  1703, -1703,  -400,  2009, -1138},
    {  784, -1892,  1892,  -784,  -784,  1892, -1892,   784},
    {  400, -1138,  1703, -2009,  2009, -1703,  1138,  -400}
};

static const int TB_LUMA_QUANT_RECIP[8][8] = {
    {256, 372, 410, 256, 171, 102,  80,  67},
    {341, 341, 293, 216, 158,  71,  68,  74},
    {293, 315, 256, 171, 102,  72,  59,  73},
    {293, 241, 186, 141,  80,  47,  51,  66},
    {228, 186, 111,  73,  60,  38,  40,  53},
    {171, 117,  74,  64,  51,  39,  36,  45},
    { 84,  64,  53,  47,  40,  34,  34,  41},
    { 57,  45,  43,  42,  37,  41,  40,  41}
};

static const int TB_CHROMA_QUANT_RECIP[8][8] = {
    {241, 228, 171,  87, 41, 41, 41, 41},
    {228, 195, 158,  62, 41, 41, 41, 41},
    {171, 158,  73,  41, 41, 41, 41, 41},
    { 87,  62,  41,  41, 41, 41, 41, 41},
    { 41,  41,  41,  41, 41, 41, 41, 41},
    { 41,  41,  41,  41, 41, 41, 41, 41},
    { 41,  41,  41,  41, 41, 41, 41, 41},
    { 41,  41,  41,  41, 41, 41, 41, 41}
};


/* ============================================================
 * Signed fixed-point rounding
 *
 * This reproduces exactly the rounding used in my_core.cpp:
 *
 * positive:
 *     (value + 2048) >> 12
 *
 * negative:
 *     -(((-value) + 2048) >> 12)
 * ============================================================ */

static int signed_round_shift(
    long long value,
    int shift)
{
    const long long half =
        1LL << (shift - 1);

    if (value >= 0)
    {
        return (int)(
            (value + half) >> shift
        );
    }

    return (int)(
        -(((-value) + half) >> shift)
    );
}


/* ============================================================
 * Convert an integer to the signed value represented by
 * its lowest eight bits.
 *
 * This reproduces ap_int<8> behavior.
 * ============================================================ */

static int wrap_to_signed_8(
    int value)
{
    int result =
        value & 0xFF;

    if (result >= 128)
    {
        result -= 256;
    }

    return result;
}


/* ============================================================
 * Software golden model for one 8×8 block
 * ============================================================ */

static void compute_expected_block(
    const unsigned char input[8][8],
    bool is_luma,
    int expected[8][8])
{
    int centered[8][8];
    int first_pass[8][8];
    int second_pass[8][8];

    /*
     * JPEG level shift.
     */
    for (int row = 0; row < 8; row++)
    {
        for (int col = 0; col < 8; col++)
        {
            centered[row][col] =
                (int)input[row][col] - 128;
        }
    }

    /*
     * First 1D DCT:
     *
     * Apply the DCT to every input row.
     */
    for (int row = 0; row < 8; row++)
    {
        for (int frequency = 0;
             frequency < 8;
             frequency++)
        {
            long long sum = 0;

            for (int col = 0; col < 8; col++)
            {
                sum +=
                    (long long)centered[row][col] *
                    TB_DCT_COEFF[frequency][col];
            }

            first_pass[row][frequency] =
                signed_round_shift(
                    sum,
                    DCT_SHIFT
                );
        }
    }

    /*
     * Second 1D DCT:
     *
     * Apply the DCT vertically to every intermediate column.
     */
    for (int horizontal_frequency = 0;
         horizontal_frequency < 8;
         horizontal_frequency++)
    {
        for (int vertical_frequency = 0;
             vertical_frequency < 8;
             vertical_frequency++)
        {
            long long sum = 0;

            for (int row = 0; row < 8; row++)
            {
                sum +=
                    (long long)
                    first_pass[row][horizontal_frequency] *
                    TB_DCT_COEFF[vertical_frequency][row];
            }

            second_pass
                [vertical_frequency]
                [horizontal_frequency] =
                    signed_round_shift(
                        sum,
                        DCT_SHIFT
                    );
        }
    }

    /*
     * Pointwise quantization.
     */
    for (int row = 0; row < 8; row++)
    {
        for (int col = 0; col < 8; col++)
        {
            int reciprocal;

            if (is_luma)
            {
                reciprocal =
                    TB_LUMA_QUANT_RECIP[row][col];
            }
            else
            {
                reciprocal =
                    TB_CHROMA_QUANT_RECIP[row][col];
            }

            long long product =
                (long long)second_pass[row][col] *
                reciprocal;

            int quantized =
                signed_round_shift(
                    product,
                    QUANT_SHIFT
                );

            expected[row][col] =
                wrap_to_signed_8(
                    quantized
                );
        }
    }
}


/* ============================================================
 * Pack one row of eight pixels into one 64-bit AXI word
 * ============================================================ */

static axis64_t pack_input_row(
    const unsigned char pixels[8],
    bool last)
{
    axis64_t word;

    word.data = 0;
    word.keep = 0xFF;
    word.strb = 0xFF;
    word.last = last ? 1 : 0;

    for (int col = 0; col < 8; col++)
    {
        word.data.range(
            8 * col + 7,
            8 * col
        ) = pixels[col];
    }

    return word;
}


/* ============================================================
 * Extract one signed 8-bit coefficient from an output word
 * ============================================================ */

static int unpack_output_coefficient(
    const axis64_t &word,
    int col)
{
    ap_uint<8> raw =
        word.data.range(
            8 * col + 7,
            8 * col
        );

    int value =
        raw.to_uint();

    if (value >= 128)
    {
        value -= 256;
    }

    return value;
}


/* ============================================================
 * Print one output block
 * ============================================================ */

static void print_output_block(
    int block,
    const int output[8][8])
{
    std::cout
        << "Block "
        << block
        << ((block < LUMA_BLOCKS) ? " (Y)" : " (Chroma)")
        << std::endl;

    for (int row = 0; row < 8; row++)
    {
        for (int col = 0; col < 8; col++)
        {
            std::cout.width(5);
            std::cout << output[row][col];
        }

        std::cout << std::endl;
    }

    std::cout << std::endl;
}


/* ============================================================
 * Run one six-block test
 * ============================================================ */

static bool run_test(
    const char *test_name,
    const unsigned char input[BLOCKS_PER_GROUP][8][8],
    bool print_results)
{
    hls::stream<axis64_t> input_stream;
    hls::stream<axis64_t> output_stream;

    int expected[BLOCKS_PER_GROUP][8][8];
    int received[BLOCKS_PER_GROUP][8][8];

    /*
     * Calculate the expected result for all six blocks.
     */
    for (int block = 0;
         block < BLOCKS_PER_GROUP;
         block++)
    {
        bool is_luma =
            block < LUMA_BLOCKS;

        compute_expected_block(
            input[block],
            is_luma,
            expected[block]
        );
    }

    /*
     * Send:
     *
     * 6 blocks × 8 rows = 48 input AXI words.
     */
    for (int block = 0;
         block < BLOCKS_PER_GROUP;
         block++)
    {
        for (int row = 0; row < 8; row++)
        {
            bool input_last =
                (block == BLOCKS_PER_GROUP - 1) &&
                (row == 7);

            axis64_t input_word =
                pack_input_row(
                    input[block][row],
                    input_last
                );

            input_stream.write(
                input_word
            );
        }
    }

    /*
     * Run the HLS design.
     *
     * my_core processes exactly one six-block group.
     */
    my_core(
        input_stream,
        output_stream
    );

    int errors = 0;
    int printed_errors = 0;

    /*
     * Read:
     *
     * 6 blocks × 8 rows = 48 output AXI words.
     */
    for (int block = 0;
         block < BLOCKS_PER_GROUP;
         block++)
    {
        for (int row = 0; row < 8; row++)
        {
            if (output_stream.empty())
            {
                std::cerr
                    << test_name
                    << ": missing output at block "
                    << block
                    << ", row "
                    << row
                    << std::endl;

                return false;
            }

            axis64_t output_word =
                output_stream.read();

            /*
             * Check AXI byte-valid signals.
             */
            if (output_word.keep != 0xFF)
            {
                if (printed_errors < 20)
                {
                    std::cerr
                        << test_name
                        << ": invalid TKEEP at block "
                        << block
                        << ", row "
                        << row
                        << std::endl;
                }

                errors++;
                printed_errors++;
            }

            if (output_word.strb != 0xFF)
            {
                if (printed_errors < 20)
                {
                    std::cerr
                        << test_name
                        << ": invalid TSTRB at block "
                        << block
                        << ", row "
                        << row
                        << std::endl;
                }

                errors++;
                printed_errors++;
            }

            /*
             * Your current my_core asserts TLAST only on the
             * final row of the sixth block.
             */
            bool expected_last =
                (block == BLOCKS_PER_GROUP - 1) &&
                (row == 7);

            bool received_last =
                output_word.last == 1;

            if (received_last != expected_last)
            {
                if (printed_errors < 20)
                {
                    std::cerr
                        << test_name
                        << ": TLAST mismatch at block "
                        << block
                        << ", row "
                        << row
                        << ". Expected "
                        << expected_last
                        << ", received "
                        << received_last
                        << std::endl;
                }

                errors++;
                printed_errors++;
            }

            /*
             * Unpack and compare the eight coefficients.
             */
            for (int col = 0; col < 8; col++)
            {
                int value =
                    unpack_output_coefficient(
                        output_word,
                        col
                    );

                received[block][row][col] =
                    value;

                if (value != expected[block][row][col])
                {
                    if (printed_errors < 20)
                    {
                        std::cerr
                            << test_name
                            << ": mismatch at block "
                            << block
                            << ", coefficient ["
                            << row
                            << "]["
                            << col
                            << "]"
                            << ". Expected "
                            << expected[block][row][col]
                            << ", received "
                            << value
                            << std::endl;
                    }

                    errors++;
                    printed_errors++;
                }
            }
        }
    }

    /*
     * The core should consume all 48 input words.
     */
    if (!input_stream.empty())
    {
        std::cerr
            << test_name
            << ": input stream was not fully consumed"
            << std::endl;

        errors++;
    }

    /*
     * The core should generate exactly 48 output words.
     */
    if (!output_stream.empty())
    {
        std::cerr
            << test_name
            << ": unexpected additional output words"
            << std::endl;

        errors++;
    }

    if (print_results)
    {
        std::cout
            << std::endl
            << "Results for "
            << test_name
            << ":"
            << std::endl
            << std::endl;

        for (int block = 0;
             block < BLOCKS_PER_GROUP;
             block++)
        {
            print_output_block(
                block,
                received[block]
            );
        }
    }

    if (errors == 0)
    {
        std::cout
            << "[PASS] "
            << test_name
            << std::endl;

        return true;
    }

    std::cerr
        << "[FAIL] "
        << test_name
        << " -- "
        << errors
        << " error(s)"
        << std::endl;

    return false;
}


/* ============================================================
 * Fill all six blocks with one constant pixel value
 * ============================================================ */

static void fill_constant_blocks(
    unsigned char blocks[BLOCKS_PER_GROUP][8][8],
    unsigned char value)
{
    for (int block = 0;
         block < BLOCKS_PER_GROUP;
         block++)
    {
        for (int row = 0; row < 8; row++)
        {
            for (int col = 0; col < 8; col++)
            {
                blocks[block][row][col] =
                    value;
            }
        }
    }
}


/* ============================================================
 * Fill the six blocks with deterministic non-constant data
 * ============================================================ */

static void fill_pattern_blocks(
    unsigned char blocks[BLOCKS_PER_GROUP][8][8])
{
    for (int block = 0;
         block < BLOCKS_PER_GROUP;
         block++)
    {
        for (int row = 0; row < 8; row++)
        {
            for (int col = 0; col < 8; col++)
            {
                int value =
                    17 +
                    block * 29 +
                    row * 13 +
                    col * 7 +
                    row * col * 3;

                blocks[block][row][col] =
                    (unsigned char)(value & 0xFF);
            }
        }
    }
}


/* ============================================================
 * Testbench entry point
 * ============================================================ */

int main()
{
    bool all_passed = true;

    unsigned char blocks[BLOCKS_PER_GROUP][8][8];


    /* --------------------------------------------------------
     * Test 1:
     *
     * Pixel value 128 becomes zero after level shifting.
     * Every output coefficient must be zero.
     * -------------------------------------------------------- */

    fill_constant_blocks(
        blocks,
        128
    );

    all_passed &=
        run_test(
            "Zero block test",
            blocks,
            false
        );


    /* --------------------------------------------------------
     * Test 2:
     *
     * Constant pixel value 160.
     *
     * The fixed-point implementation should produce:
     *
     * Y blocks:
     *     DC = 16
     *     all AC coefficients = 0
     *
     * Cb/Cr blocks:
     *     DC = 15
     *     all AC coefficients = 0
     * -------------------------------------------------------- */

    fill_constant_blocks(
        blocks,
        160
    );

    all_passed &=
        run_test(
            "Constant block test",
            blocks,
            true
        );


    /* --------------------------------------------------------
     * Test 3:
     *
     * Six non-constant blocks.
     *
     * This verifies all DCT and quantization positions.
     * -------------------------------------------------------- */

    fill_pattern_blocks(
        blocks
    );

    all_passed &=
        run_test(
            "Pattern block test",
            blocks,
            true
        );


    /* --------------------------------------------------------
     * Final result
     * -------------------------------------------------------- */

    if (all_passed)
    {
        std::cout
            << std::endl
            << "================================"
            << std::endl
            << "ALL TESTS PASSED"
            << std::endl
            << "================================"
            << std::endl;

        return 0;
    }

    std::cerr
        << std::endl
        << "================================"
        << std::endl
        << "ONE OR MORE TESTS FAILED"
        << std::endl
        << "================================"
        << std::endl;

    return 1;
}