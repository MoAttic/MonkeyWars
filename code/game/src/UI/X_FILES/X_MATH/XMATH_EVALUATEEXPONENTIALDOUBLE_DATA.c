#include "COMMON/OBJRECAT3CV2.H"

#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_xmathExponentialUpperLimit = BBDFFFFFA0000001 = -2.7105049465376212e-20
   +0x08 k_xmathExponentialLowerLimit = 3BDFFFFFA0000001 = 2.7105049465376212e-20
   +0x10 k_xmathExponentialInitialResult = 3FF0000000000000 = 1.0
   +0x18 k_xmathExponentialBaseTwoScale = 3FF7154760000000 = 1.4426950216293335
   +0x20 k_xmathExponentialRoundingAndDenominatorConstant = 3FE0000000000000 = 0.5
   +0x28 k_xmathExponentialReductionLeadingTerm = 3FE6300000000000 = 0.693359375
   +0x30 k_xmathExponentialReductionTrailingTerm = 3F2BD01060000001 = 0.00021219444170128557
   +0x38 k_xmathExponentialNumeratorCubicCoefficient = 3EF152A460000000 = 1.652032915444579e-05
   +0x40 k_xmathExponentialNumeratorLinearCoefficient = 3F7C70E460000000 = 0.006943599786609411
   +0x48 k_xmathExponentialDenominatorQuadraticCoefficient = 3F403F9960000000 = 0.00049586285604164
   +0x50 k_xmathExponentialDenominatorLinearCoefficient = 3FAC718E80000000 = 0.0555538684129715
   +0x58 k_xmathExponentialNumeratorConstant = 3FD0000000000000 = 0.25 */
const double k_xmathEvaluateexponentialdoubleDataConstantWords[12] = {
    -2.7105049465376212e-20,
    2.7105049465376212e-20,
    1.0,
    1.4426950216293335,
    0.5,
    0.693359375,
    0.00021219444170128557,
    1.652032915444579e-05,
    0.006943599786609411,
    0.00049586285604164,
    0.0555538684129715,
    0.25,
};
#endif
