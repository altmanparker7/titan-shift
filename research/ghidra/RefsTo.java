// Print every reference to each given address, with the function it sits in.
// Usage: -postScript RefsTo.java <addr> [addr...]
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class RefsTo extends GhidraScript {
    @Override
    public void run() throws Exception {
        for (String arg : getScriptArgs()) {
            Address a = toAddr(arg);
            println("=== REFS TO " + a);
            for (Reference r : currentProgram.getReferenceManager().getReferencesTo(a)) {
                Function f = getFunctionContaining(r.getFromAddress());
                println("  from " + r.getFromAddress() + " " + r.getReferenceType() + " in "
                        + (f == null ? "<no function>" : f.getName()));
            }
        }
    }
}
