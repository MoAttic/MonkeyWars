#ifndef PORT_VALUE_BITS_H
#define PORT_VALUE_BITS_H

/* Pass a packed record using the callee's argument type. Evaluate the source once. */
#define VALUE_BITS(type, source)                                                     \
    __extension__ ({                                                                 \
        __typeof__(source) value_bits_source = (source);                             \
        type value_bits_result;                                                      \
        _Static_assert(sizeof(value_bits_result) == sizeof(value_bits_source),        \
                       "packed argument size mismatch");                             \
        __builtin_memcpy(&value_bits_result, &value_bits_source, sizeof(type));        \
        value_bits_result;                                                           \
    })
#endif
