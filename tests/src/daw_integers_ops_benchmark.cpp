// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)

#include <daw/daw_benchmark.h>
#include <daw/integers/daw_signed.h>
#include <daw/integers/daw_unsigned.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {
	constexpr std::size_t data_size = 16'384;
	constexpr std::size_t repetitions = 32;
	constexpr std::size_t trials = 7;

	struct measurement {
		double ns_per_op;
		std::uint64_t checksum;
	};

	[[nodiscard]] std::uint64_t next_random( std::uint64_t &state ) {
		state += 0x9E3779B97F4A7C15ULL;
		auto value = state;
		value = ( value ^ ( value >> 30U ) ) * 0xBF58476D1CE4E5B9ULL;
		value = ( value ^ ( value >> 27U ) ) * 0x94D049BB133111EBULL;
		return value ^ ( value >> 31U );
	}

	template<typename T>
	[[nodiscard]] T sample( std::uint64_t &state, std::uint64_t bound ) {
		if constexpr( std::is_unsigned_v<T> ) {
			return static_cast<T>( next_random( state ) % ( bound + 1U ) );
		} else {
			auto const span = bound * 2U + 1U;
			auto const value =
			  static_cast<std::int64_t>( next_random( state ) % span ) -
			  static_cast<std::int64_t>( bound );
			return static_cast<T>( value );
		}
	}

	template<typename Function>
	[[nodiscard]] measurement measure( Function const &function ) {
		auto run = [&] {
			std::uint64_t checksum = 0;
			for( std::size_t repeat = 0; repeat < repetitions; ++repeat ) {
				for( std::size_t index = 0; index < data_size; ++index ) {
					using result_t = std::invoke_result_t<Function, std::size_t>;
					using unsigned_t = std::make_unsigned_t<result_t>;
					auto const result = function( index );
					daw::do_not_optimize( result );
					checksum +=
					  static_cast<std::uint64_t>( static_cast<unsigned_t>( result ) );
				}
			}
			daw::do_not_optimize( checksum );
			return checksum;
		};

		(void)run( );
		double best = std::numeric_limits<double>::max( );
		std::uint64_t checksum = 0;
		for( std::size_t trial = 0; trial < trials; ++trial ) {
			auto const start = std::chrono::steady_clock::now( );
			checksum = run( );
			auto const finish = std::chrono::steady_clock::now( );
			auto const elapsed =
			  std::chrono::duration<double, std::nano>( finish - start ).count( );
			best = std::min( best, elapsed );
		}
		return { best / static_cast<double>( data_size * repetitions ), checksum };
	}

	template<typename Integer>
	struct inputs {
		using value_type = typename Integer::value_type;

		std::vector<value_type> native_lhs;
		std::vector<value_type> native_rhs;
		std::vector<Integer> integer_lhs;
		std::vector<Integer> integer_rhs;
	};

	template<typename Integer>
	[[nodiscard]] inputs<Integer> make_inputs( std::uint64_t bound,
	                                           bool nonzero_rhs ) {
		using value_type = typename Integer::value_type;
		inputs<Integer> result;
		result.native_lhs.reserve( data_size );
		result.native_rhs.reserve( data_size );
		result.integer_lhs.reserve( data_size );
		result.integer_rhs.reserve( data_size );

		std::uint64_t state = 0xDA17'1E67'B3C4'2905ULL + sizeof( value_type );
		for( std::size_t index = 0; index < data_size; ++index ) {
			auto lhs = sample<value_type>( state, bound );
			auto rhs = sample<value_type>( state, bound );
			if constexpr( std::is_unsigned_v<value_type> ) {
				// Keep subtraction on the common, non-overflow path so every policy
				// has the same result and can be compared with the native operation.
				if( lhs < rhs ) {
					std::swap( lhs, rhs );
				}
			}
			if( nonzero_rhs and rhs == value_type{ 0 } ) {
				rhs = value_type{ 1 };
			}
			result.native_lhs.push_back( lhs );
			result.native_rhs.push_back( rhs );
			result.integer_lhs.emplace_back( lhs );
			result.integer_rhs.emplace_back( rhs );
		}
		return result;
	}

#define DAW_BINARY_OPERATION(                                    \
  operation_name, symbol, method_prefix, rhs_nonzero )           \
	struct operation_name {                                        \
		static constexpr std::string_view name = #symbol;            \
		static constexpr bool nonzero_rhs = rhs_nonzero;             \
		template<typename T>                                         \
		[[nodiscard]] static constexpr T native( T lhs, T rhs ) {    \
			return static_cast<T>( lhs symbol rhs );                   \
		}                                                            \
		template<typename I>                                         \
		[[nodiscard]] static constexpr I op( I lhs, I rhs ) {        \
			return lhs symbol rhs;                                     \
		}                                                            \
		template<typename I>                                         \
		[[nodiscard]] static constexpr I checked( I lhs, I rhs ) {   \
			return lhs.method_prefix##_checked( rhs );                 \
		}                                                            \
		template<typename I>                                         \
		[[nodiscard]] static constexpr I unchecked( I lhs, I rhs ) { \
			return lhs.method_prefix##_unchecked( rhs );               \
		}                                                            \
		template<typename I>                                         \
		[[nodiscard]] static constexpr I wrapped( I lhs, I rhs ) {   \
			return lhs.method_prefix##_wrapped( rhs );                 \
		}                                                            \
		template<typename I>                                         \
		[[nodiscard]] static constexpr I saturated( I lhs, I rhs ) { \
			return lhs.method_prefix##_saturated( rhs );               \
		}                                                            \
	}

	DAW_BINARY_OPERATION( add_op, +, add, false );
	DAW_BINARY_OPERATION( sub_op, -, sub, false );
	DAW_BINARY_OPERATION( mul_op, *, mul, false );
	DAW_BINARY_OPERATION( div_op, /, div, true );
	DAW_BINARY_OPERATION( rem_op, %, rem, true );

#undef DAW_BINARY_OPERATION

	template<typename Integer, typename Operation>
	void benchmark_operation( std::string_view integer_name,
	                          std::uint64_t bound ) {
		using value_type = typename Integer::value_type;
		auto const values = make_inputs<Integer>( bound, Operation::nonzero_rhs );

		auto const native = measure( [&]( std::size_t index ) {
			return Operation::native( values.native_lhs[index],
			                          values.native_rhs[index] );
		} );
		auto print = [&]( std::string_view variant, measurement result ) {
			if( result.checksum != native.checksum ) {
				std::cerr << "checksum mismatch for " << integer_name << ' '
				          << Operation::name << ' ' << variant << '\n';
				std::exit( EXIT_FAILURE );
			}
			std::cout << std::left << std::setw( 14 ) << integer_name
			          << std::setw( 5 ) << Operation::name << std::setw( 12 )
			          << variant << std::right << std::fixed << std::setprecision( 3 )
			          << std::setw( 12 ) << result.ns_per_op << std::setw( 12 )
			          << result.ns_per_op / native.ns_per_op << '\n';
		};
		auto integer_measurement = [&]( auto operation ) {
			return measure( [&]( std::size_t index ) -> value_type {
				return operation( values.integer_lhs[index], values.integer_rhs[index] )
				  .value( );
			} );
		};

		print( "native", native );
		print( "operator", integer_measurement( []( Integer lhs, Integer rhs ) {
			       return Operation::op( lhs, rhs );
		       } ) );
		print( "checked", integer_measurement( []( Integer lhs, Integer rhs ) {
			       return Operation::checked( lhs, rhs );
		       } ) );
		print( "unchecked", integer_measurement( []( Integer lhs, Integer rhs ) {
			       return Operation::unchecked( lhs, rhs );
		       } ) );
		print( "wrapped", integer_measurement( []( Integer lhs, Integer rhs ) {
			       return Operation::wrapped( lhs, rhs );
		       } ) );
		print( "saturated", integer_measurement( []( Integer lhs, Integer rhs ) {
			       return Operation::saturated( lhs, rhs );
		       } ) );
	}

	template<typename Integer>
	void benchmark_integer( std::string_view name ) {
		using value_type = typename Integer::value_type;
		auto constexpr arithmetic_bound =
		  static_cast<std::uint64_t>( std::numeric_limits<value_type>::max( ) ) /
		  4U;
		auto constexpr multiply_bound = [] {
			if constexpr( sizeof( value_type ) == 1 ) {
				return std::uint64_t{ 7 };
			} else if constexpr( sizeof( value_type ) == 2 ) {
				return std::uint64_t{ 100 };
			} else if constexpr( sizeof( value_type ) == 4 ) {
				return std::uint64_t{ 30'000 };
			} else {
				return std::uint64_t{ 1'000'000'000 };
			}
		}( );

		benchmark_operation<Integer, add_op>( name, arithmetic_bound );
		benchmark_operation<Integer, sub_op>( name, arithmetic_bound );
		benchmark_operation<Integer, mul_op>( name, multiply_bound );
		benchmark_operation<Integer, div_op>( name, arithmetic_bound );
		benchmark_operation<Integer, rem_op>( name, arithmetic_bound );
	}
} // namespace

int main( ) {
	std::cout << "integer arithmetic fast-path cost\n"
	             "(minimum of 7 trials, 524288 operations per trial)\n\n"
	          << std::left << std::setw( 14 ) << "type" << std::setw( 5 ) << "op"
	          << std::setw( 12 ) << "variant" << std::right << std::setw( 12 )
	          << "ns/op" << std::setw( 12 ) << "x native" << '\n';

	benchmark_integer<daw::i8>( "i8/int8_t" );
	benchmark_integer<daw::i16>( "i16/int16_t" );
	benchmark_integer<daw::i32>( "i32/int32_t" );
	benchmark_integer<daw::i64>( "i64/int64_t" );
	benchmark_integer<daw::u8>( "u8/uint8_t" );
	benchmark_integer<daw::u16>( "u16/uint16_t" );
	benchmark_integer<daw::u32>( "u32/uint32_t" );
	benchmark_integer<daw::u64>( "u64/uint64_t" );
}
