// prints the instructions of address ranges (pairs: start end)
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.address.AddressSet;

public class DisasmRange extends GhidraScript {
    @Override public void run() throws Exception {
        String[] a = getScriptArgs();
        for (int i = 0; i + 1 < a.length; i += 2) {
            Address s = toAddr(a[i]), e = toAddr(a[i + 1]);
            println("### RANGE " + a[i] + " - " + a[i + 1]);
            Address p = s;
            while (p.compareTo(e) < 0) {
                Instruction in = getInstructionAt(p);
                if (in == null) { disassemble(p); in = getInstructionAt(p); }
                if (in == null) { println(p + "  ??"); p = p.add(1); continue; }
                println(p + "  " + in.toString());
                p = p.add(in.getLength());
            }
        }
    }
}
