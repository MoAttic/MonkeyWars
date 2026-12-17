#ifndef MATH_DOUBLEBITS_H
#define MATH_DOUBLEBITS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
extern float k_xmathArcTangentPolynomialLeadingCoefficient;




extern double k_xmathExponentialNumeratorConstant;



extern double k_xmathVectorAnglePeriodDouble;

extern float k_xmathArcCosineCoefficientPairOne[2];

extern float k_xmathArcSineCoefficientPairOne[2];

extern double k_xmathExponentSpecialValue;

extern float k_xmathPlaneDenominatorLowerTolerance;



extern double k_xmathExponentialInitialResult;

extern float k_xmathArcTangentCoefficientPairOne[2];

extern double k_xmathExponentialUpperLimit;

extern float k_xmathTangentCosinePhaseOffset;

extern double k_xmathExponentialDenominatorLinearCoefficient;

extern double k_xmathExponentialBaseTwoScale;


extern double k_xmathExponentialNumeratorCubicCoefficient;


extern float k_xmathArcCosineLowerClamp;

extern double k_xmathExponentialRoundingAndDenominatorConstant;

extern f32 XMath_EvaluateArcTangent(f32 value);

extern float k_xmathCosinePhaseOffset;


extern float k_xmathArcTangentCoefficientAndOffset[2];


extern f32 XMath_EvaluateArcCosine(f32 x);

extern float k_xmathArcCosineCoefficientAndOffset[2];


extern float k_xmathArcTangentCoefficientPairThree[2];

extern f64 XMath_EvaluateExponentialDouble(f64 x);

extern double k_xmathExponentialReductionTrailingTerm;

extern double k_xmathExponentialDenominatorQuadraticCoefficient;


extern f64 Log10Double(f64 value);

extern float k_xmathArcSineCoefficientPairTwo[2];




extern float k_xmathArcSineClampConstants[2];

extern f32 XMath_EvaluateTangent(f32 angle);


extern double k_xmathNaturalLogToBaseTenScale;

extern double k_xmathExponentialLowerLimit;


extern float k_xmathPlaneDenominatorUpperTolerance;

extern f64 XMath_SplitDoubleExponent(f64 value, s32 *exponentOut);

extern float k_xmathArcTangentReductionUnit;

extern float k_xmathVectorAngleUpperThreshold;

extern float k_xmathPlaneParallelFraction;

/* IEEE-754 binary64 bits as a native integer, independent of memory byte order. */
static inline u64 DoubleBits_FromValue(f64 value)
{
    u64 bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline f64 DoubleBits_WithHighWord(u32 low, u32 high)
{
    u64 bits = ((u64)high << 32) | low;
    f64 value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

extern double k_xmathExponentialNumeratorLinearCoefficient;

extern double k_xmathExponentialReductionLeadingTerm;

extern float k_xmathArcSineCoefficientPairThree[2];

extern float k_xmathArcCosineCoefficientPairTwo[2];

extern float k_xmathArcSineResultConstants[2];


extern double k_xmathPositiveAnglePeriodDouble;

extern float k_xmathPositiveAngleModuloThreshold;

extern float k_xmathArcTangentCoefficientPairTwo[2];
#endif
