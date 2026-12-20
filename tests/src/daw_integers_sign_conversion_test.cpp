// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/daw_integer
//

#include <daw/daw_integer.h>

#include <daw/daw_ensure.h>

#include <cstdint>
#include <type_traits>

static_assert( std::is_same_v<decltype( daw::i8{ }.as_unsigned( ) ), daw::u8> );
static_assert( std::is_same_v<decltype( daw::i64{ }.as_unsigned( ) ), daw::u64> );
static_assert( std::is_same_v<decltype( daw::u16{ }.as_signed( ) ), daw::i16> );
static_assert( std::is_same_v<decltype( daw::u32{ }.as_signed( ) ), daw::i32> );

// Builtin integers convert implicitly only when the sign matches and the value
// always fits.  Sign changes must be explicit, even when the value fits
static_assert( std::is_convertible_v<std::int8_t, daw::i16> );
static_assert( std::is_convertible_v<std::uint8_t, daw::u16> );
static_assert( not std::is_convertible_v<std::int8_t, daw::u16> );
static_assert( not std::is_convertible_v<std::int32_t, daw::u64> );
static_assert( not std::is_convertible_v<std::uint8_t, daw::i16> );
static_assert( not std::is_convertible_v<std::uint32_t, daw::i64> );
static_assert( not std::is_convertible_v<bool, daw::i8> );
static_assert( not std::is_convertible_v<bool, daw::u8> );
static_assert( std::is_constructible_v<daw::u16, std::int8_t> );
static_assert( std::is_constructible_v<daw::i16, std::uint8_t> );
static_assert( not std::is_assignable_v<daw::u32 &, std::int32_t> );
static_assert( not std::is_assignable_v<daw::i64 &, std::uint32_t> );

// Enums are explicitly constructible from their underlying value, never
// implicitly convertible
namespace {
	enum class scoped_i8 : std::int8_t { neg = -1, pos = 42 };
	enum class scoped_u64 : std::uint64_t { big = 0xFFFF'FFFF'FFFF'FFFFULL };
	enum unscoped_u8 : std::uint8_t { unscoped_value = 200 };
} // namespace

static_assert( std::is_constructible_v<daw::i32, scoped_i8> );
static_assert( std::is_constructible_v<daw::u32, scoped_i8> );
static_assert( std::is_constructible_v<daw::u8, scoped_u64> );
static_assert( std::is_constructible_v<daw::i16, unscoped_u8> );
static_assert( not std::is_convertible_v<scoped_i8, daw::i32> );
static_assert( not std::is_convertible_v<unscoped_u8, daw::u8> );
static_assert( not std::is_assignable_v<daw::i32 &, scoped_i8> );
static_assert( daw::i8( scoped_i8::neg ) == daw::i8( -1 ) );
static_assert( daw::i64( scoped_i8::pos ) == daw::i64( 42 ) );
static_assert( daw::u16( unscoped_value ) == daw::u16( 200U ) );
static_assert( daw::i16( unscoped_value ) == daw::i16( 200 ) );
static_assert( daw::u64( scoped_u64::big ) == daw::u64::max( ) );
static_assert( daw::u8( scoped_u64::big, daw::u8::unchecked ) ==
               daw::u8::max( ) );
static_assert( daw::u8( scoped_i8::neg, daw::u8::unchecked ) ==
               daw::u8::max( ) );

// Strong integer enums such as daw::UInt64 are integral per daw::is_integral_v
// and must take the integer constructors rather than being ambiguous with the
// enum constructors.  daw_json_link parses into daw::UInt64 and casts to the
// result type
static_assert( std::is_enum_v<daw::UInt64> and daw::is_integral_v<daw::UInt64> );
static_assert( std::is_constructible_v<daw::u32, daw::UInt64> );
static_assert( std::is_constructible_v<daw::i64, daw::UInt64> );
static_assert( std::is_constructible_v<daw::u64, daw::UInt64> );
static_assert( std::is_constructible_v<daw::u32, daw::UInt64,
                                       daw::u32::unchecked_t> );
static_assert( std::is_constructible_v<daw::i64, daw::UInt64,
                                       daw::i64::unchecked_t> );
static_assert( daw::u32( daw::UInt64{ 123456 } ) == daw::u32( 123456U ) );
static_assert( daw::i64( daw::UInt64{ 42 } ) == daw::i64( 42 ) );
static_assert( daw::u64( daw::UInt64{ 0xFFFF'FFFF'FFFF'FFFFULL } ) ==
               daw::u64::max( ) );
static_assert( daw::u8( daw::UInt64{ 0x1FF }, daw::u8::unchecked ) ==
               daw::u8::max( ) );

namespace {
	template<typename Signed, typename Unsigned>
	constexpr bool test_casts( ) {
		bool r = true;
		r &= Signed{ 0 }.as_unsigned( ) == Unsigned{ 0U };
		r &= Signed{ 42 }.as_unsigned( ) == Unsigned{ 42U };
		r &= Unsigned{ 42U }.as_signed( ) == Signed{ 42 };
		r &= Unsigned{ 0U }.as_signed( ) == Signed{ 0 };
		// Out of range values keep the two's complement bits, like static_cast
		r &= Signed{ -1 }.as_unsigned( ) == Unsigned::max( );
		r &= Unsigned::max( ).as_signed( ) == Signed{ -1 };
		r &= Signed::min( ).as_unsigned( ) ==
		     Unsigned( Unsigned::max( ).value( ) / 2U + 1U );
		r &= Signed::min( ).as_unsigned( ).as_signed( ) == Signed::min( );
		r &= Signed::max( ).as_unsigned( ).as_signed( ) == Signed::max( );
		r &= Unsigned::max( ).as_signed( ).as_unsigned( ) == Unsigned::max( );
		return r;
	}

	template<typename Signed, typename Unsigned>
	constexpr bool test_exact_in_range( ) {
		bool r = true;
		r &= Signed{ 0 }.as_exact_unsigned( ) == Unsigned{ 0U };
		r &= Signed{ 42 }.as_exact_unsigned( ) == Unsigned{ 42U };
		r &= Unsigned{ 42U }.as_exact_signed( ) == Signed{ 42 };
		r &= Signed::max( ).as_exact_unsigned( ).as_exact_signed( ) ==
		     Signed::max( );
		return r;
	}

	template<typename Signed, typename Unsigned>
	void test_exact_out_of_range( int &error_count ) {
		auto const before = error_count;
		// Out of range values report overflow and keep the two's complement bits
		daw_ensure( Signed{ -1 }.as_exact_unsigned( ) == Unsigned::max( ) );
		daw_ensure( error_count == before + 1 );
		daw_ensure( Signed::min( ).as_exact_unsigned( ) ==
		            Signed::min( ).as_unsigned( ) );
		daw_ensure( error_count == before + 2 );
		daw_ensure( Unsigned::max( ).as_exact_signed( ) == Signed{ -1 } );
		daw_ensure( error_count == before + 3 );
		auto const first_too_big = Signed::max( ).as_unsigned( ) + Unsigned{ 1U };
		daw_ensure( first_too_big.as_exact_signed( ) == Signed::min( ) );
		daw_ensure( error_count == before + 4 );
	}
} // namespace

static_assert( test_casts<daw::i8, daw::u8>( ) );
static_assert( test_casts<daw::i16, daw::u16>( ) );
static_assert( test_casts<daw::i32, daw::u32>( ) );
static_assert( test_casts<daw::i64, daw::u64>( ) );
static_assert( test_exact_in_range<daw::i8, daw::u8>( ) );
static_assert( test_exact_in_range<daw::i16, daw::u16>( ) );
static_assert( test_exact_in_range<daw::i32, daw::u32>( ) );
static_assert( test_exact_in_range<daw::i64, daw::u64>( ) );

int main( ) {
	auto error_count = 0;
	auto handler = [&]( daw::integers::IntegerErrorType ) { ++error_count; };
	daw::integers::register_integer_overflow_handler( handler );
	daw::integers::register_integer_div_by_zero_handler( handler );

	daw_ensure( test_casts<daw::i8, daw::u8>( ) );
	daw_ensure( test_casts<daw::i16, daw::u16>( ) );
	daw_ensure( test_casts<daw::i32, daw::u32>( ) );
	daw_ensure( test_casts<daw::i64, daw::u64>( ) );
	daw_ensure( error_count == 0 );

	test_exact_out_of_range<daw::i8, daw::u8>( error_count );
	test_exact_out_of_range<daw::i16, daw::u16>( error_count );
	test_exact_out_of_range<daw::i32, daw::u32>( error_count );
	test_exact_out_of_range<daw::i64, daw::u64>( error_count );

	// Out of range enum values are reported like out of range integers
	auto const before_enum = error_count;
	(void)daw::u32( scoped_i8::neg );
	daw_ensure( error_count == before_enum + 1 );
	(void)daw::i8( unscoped_value );
	daw_ensure( error_count == before_enum + 2 );
	(void)daw::u8( scoped_u64::big );
	daw_ensure( error_count == before_enum + 3 );
	(void)daw::u8( scoped_i8::pos );
	daw_ensure( error_count == before_enum + 3 );

	// Out of range strong integer enum values take the checked integer path
	(void)daw::u32( daw::UInt64{ 0x1'0000'0000ULL } );
	daw_ensure( error_count == before_enum + 4 );
	(void)daw::i64( daw::UInt64{ 0x8000'0000'0000'0000ULL } );
	daw_ensure( error_count == before_enum + 5 );
	(void)daw::u32( daw::UInt64{ 0xFFFF'FFFFULL } );
	daw_ensure( error_count == before_enum + 5 );
}
