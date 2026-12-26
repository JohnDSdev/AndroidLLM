package com.johndsdev.androidllm.superintelligence

import org.junit.Assert.*
import org.junit.Test

class ToolsTest {
    @Test fun arithmetic() {
        assertEquals(14.0, Calculator.evaluate("2+3*4"), 1e-10)
        assertEquals(512.0, Calculator.evaluate("2^3^2"), 1e-10)
        assertEquals(-4.0, Calculator.evaluate("-2^2"), 1e-10)
        assertEquals(0.25, Calculator.evaluate("2^-2"), 1e-10)
        assertEquals(1.0, Calculator.evaluate("sin(pi/2)"), 1e-10)
        assertEquals(5.0, Calculator.evaluate("sqrt(25)"), 1e-10)
    }
    @Test fun invalid() {
        for (s in listOf("1/0", "sqrt(-1)", "3+", "2abc", "exec(1)", "(".repeat(100)+"1"+")".repeat(100))) assertTrue(s, runCatching { Calculator.evaluate(s) }.isFailure)
    }
    @Test fun toolRouter() {
        assertEquals(ToolProtocol.Call("MATH", "2+2"), ToolProtocol.parse("<think>decide</think>\nMATH: 2+2"))
        assertNull(ToolProtocol.parse("SEARCH: cats\nMATH: 2+2"))
        assertNull(ToolProtocol.parse("<think>SEARCH: cats"))
        assertNull(ToolProtocol.parse("NONE"))
        assertNull(ToolProtocol.choose(ToolProtocol.Mode.OFF, "search cats") { error("should not route") })
        assertEquals(ToolProtocol.Call("MATH", "2+2"), ToolProtocol.choose(ToolProtocol.Mode.AUTO, "2+2") { error("should not route") })
        assertEquals(ToolProtocol.Call("SEARCH", "mars"), ToolProtocol.choose(ToolProtocol.Mode.AUTO, "/search mars") { error("should not route") })
    }
}
