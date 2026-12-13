// Dump decompiled function(s) containing the given addresses, plus caller list.
// Usage: -postScript DumpFuncs.java 0xADDR [0xADDR ...]
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;

public class DumpFuncs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        for (String a : args) {
            Address addr = toAddr(a);
            Function f = getFunctionContaining(addr);
            if (f == null) {
                println("### NO FUNCTION containing " + a);
                continue;
            }
            println("### FUNCTION " + f.getName() + " entry=" + f.getEntryPoint() + " (asked " + a + ")");
            println("### BODY_RANGE " + f.getBody().getMinAddress() + "-" + f.getBody().getMaxAddress());
            try {
                for (Function caller : f.getCallingFunctions(monitor)) {
                    println("### CALLER " + caller.getName() + " @ " + caller.getEntryPoint());
                }
            } catch (Exception e) { println("### CALLER_ERR " + e); }
            DecompileResults res = di.decompileFunction(f, 300, monitor);
            if (res != null && res.decompileCompleted()) {
                println(res.getDecompiledFunction().getC());
            } else {
                println("### DECOMP_FAILED " + (res == null ? "null" : res.getErrorMessage()));
            }
            println("### END");
        }
        di.dispose();
    }
}
