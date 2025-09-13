from functools import reduce
from sage.all import VectorSpace, GF
from sage.coding.bch_code import BCHCode
from sage.coding.decoder import DecodingError
from sage.modules.vector_mod2_dense import Vector_mod2_dense

from os import urandom
from random import sample


def noise(v: Vector_mod2_dense, n: int) -> Vector_mod2_dense:
    if n > len(v):
        raise ValueError("n cannot be larger than vector length")

    indices = sample(range(len(v)), n)

    noisy = v.__copy__()

    for i in indices:
        noisy[i] = 1 - noisy[i]

    return noisy


def byte_array_to_bits_vector(byte_array: bytes) -> Vector_mod2_dense:
    to_list = reduce(
        lambda acc, rand_byte: acc + [(rand_byte >> i) & 1 for i in range(8)],
        byte_array,
        [],
    )
    vs = VectorSpace(GF(2), len(to_list))
    return vs(to_list)


def bits_vector_to_byte_array(bits_vector: Vector_mod2_dense) -> bytes:
    bits = [int(b) & 1 for b in bits_vector]
    n = len(bits)
    return bytes(
        sum((bits[i + j] << j) for j in range(8) if i + j < n) for i in range(0, n, 8)
    )


def get_random_bits(n: int) -> Vector_mod2_dense:
    random_bits_space = VectorSpace(GF(2), n)
    return random_bits_space(byte_array_to_bits_vector(urandom(n // 8 + 1))[:n])


N = 255
T = 30
code = BCHCode(GF(2), N, T * 2 + 1)


def ss(key: Vector_mod2_dense) -> Vector_mod2_dense:
    random_x = get_random_bits(code.dimension())
    C_x = code.encode(random_x)
    return C_x + key


def rep(key_p: Vector_mod2_dense, sketch: Vector_mod2_dense) -> Vector_mod2_dense:
    C_x_p = key_p + sketch
    try:
        C_x = code.decode_to_code(C_x_p)
        mask = C_x_p + C_x
        return key_p + mask
    except DecodingError:
        print("not in decoding capacity")
        return None


key_space = VectorSpace(GF(2), N)
key = get_random_bits(N)
key_p = key_space([*key])

key_p = noise(key, 20)

helper = ss(key)
print(code.generator_polynomial())

print("key length =", N)
print("actual bits to guess =", code.dimension())
key_rep = rep(key_p, helper)
print("Decoded =", key_rep == key)
