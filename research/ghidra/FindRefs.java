// Find defined strings (or byte sequences) and report code references + containing functions.
// Usage: -postScript FindRefs.java "isPlayerHorse" "MultiplePlayer" ...
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class FindRefs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] needles = getScriptArgs();
        Memory mem = currentProgram.getMemory();
        ReferenceManager rm = currentProgram.getReferenceManager();
        Listing lst = currentProgram.getListing();

        for (String needle : needles) {
            println("=== NEEDLE: " + needle);
            byte[] nb = needle.getBytes("ISO-8859-1");
            List<Address> found = new ArrayList<>();
            Address a = mem.getMinAddress();
            while (a != null) {
                Address hit = mem.findBytes(a, nb, null, true, monitor);
                if (hit == null) break;
                found.add(hit);
                a = hit.add(1);
                if (found.size() > 40) break;
            }
            println("  occurrences: " + found.size());
            for (Address s : found) {
                println("  STRING @" + s);
                for (Reference r : rm.getReferencesTo(s)) {
                    Address from = r.getFromAddress();
                    Function f = getFunctionContaining(from);
                    String fn = (f == null) ? "<no function>" : (f.getName() + " @" + f.getEntryPoint());
                    println("     ref from " + from + " type=" + r.getReferenceType() + " in " + fn);
                }
                // also catch pointers stored in data that point at the string
                for (Reference r : rm.getReferencesTo(s)) { }
            }
            println("=== END " + needle);
        }
    }
}
