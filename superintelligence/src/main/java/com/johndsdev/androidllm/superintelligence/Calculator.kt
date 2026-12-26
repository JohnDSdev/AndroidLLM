package com.johndsdev.androidllm.superintelligence

import kotlin.math.*

/** Bounded expression parser. Never evaluates code, scripts, or arbitrary functions. */
object Calculator {
    fun evaluate(expression: String): Double {
        require(expression.length in 1..256) { "Use an expression of at most 256 characters." }
        return Parser(expression.replace('×', '*').replace('÷', '/').replace('−', '-').replace("π", "pi")).run {
            val result = sum(); skip(); require(i == s.length) { "Unexpected input at character ${i + 1}" }
            require(result.isFinite()) { "Undefined or out-of-range result" }; result
        }
    }
    private class Parser(val s: String) {
        var i = 0
        var depth = 0
        fun skip() { while (i < s.length && s[i].isWhitespace()) i++ }
        fun eat(c: Char): Boolean { skip(); return if (i < s.length && s[i] == c) { i++; true } else false }
        fun sum(): Double { var a = product(); while (true) a = when { eat('+') -> a + product(); eat('-') -> a - product(); else -> return a } }
        fun product(): Double { var a = unary(); while (true) a = when { eat('*') -> a * unary(); eat('/') -> a / unary(); eat('%') -> a % unary(); else -> return a } }
        fun unary(): Double {
            require(++depth <= 64) { "Expression is too nested" }
            try { return when { eat('+') -> unary(); eat('-') -> -unary(); else -> power() } } finally { depth-- }
        }
        fun power(): Double { val a = atom(); return if (eat('^')) a.pow(unary()) else a }
        fun atom(): Double {
            skip()
            if (eat('(')) { val a = sum(); require(eat(')')) { "Missing ')'" }; return a }
            val start = i
            while (i < s.length && s[i].isLetter()) i++
            if (i > start) {
                val id = s.substring(start, i).lowercase()
                if (id == "pi") return PI
                if (id == "e") return E
                require(eat('(')) { "Expected '(' after $id" }; val a = sum(); require(eat(')')) { "Missing ')'" }
                return when (id) { "sqrt" -> sqrt(a); "sin" -> sin(a); "cos" -> cos(a); "tan" -> tan(a); "asin" -> asin(a); "acos" -> acos(a); "atan" -> atan(a); "ln" -> ln(a); "log" -> log10(a); "abs" -> abs(a); "exp" -> exp(a); "floor" -> floor(a); "ceil" -> ceil(a); else -> error("Unknown function: $id") }
            }
            val number = NUMBER.find(s, i)?.takeIf { it.range.first == i } ?: error("Expected a number at character ${i + 1}")
            i += number.value.length; return number.value.toDouble()
        }
    }
    private val NUMBER = Regex("(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?")
}
